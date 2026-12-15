/* ==========================================================================
 * Airbag ECU - Role 8 (TST): integration and system tests TC-01 to TC-24
 * File   : system_test.cpp
 * Purpose: Host simulation of the complete ECU. Role 6 input code (SWM-01
 *          to SWM-05) feeds two Role 7 OutApp instances (channel A and B)
 *          on one shared FakeHal circuit (2oo2 output stage, HWD 7.6).
 *          A PC main ECU reads the CAN frames and applies rule A-08.
 * Basis  : VVP v0.6 7.5 (test case list), SRS v0.5 7.5 and 7.7.
 * Run    : see run_tests.sh. Writes results/system_test_results.txt and
 *          one evidence file per test case in results/evidence/.
 * Limits : 1 ms simulated cycle. No real ADC, board clocks, CAN bus or
 *          TPS3430. Board tests follow on the Arduino Due (TST 7.6).
 * ========================================================================== */
#include "Role6Output.h"
#include "fake_hal.h"
#include "out_app.h"
#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>

void corruptStateForTest();              /* Role 6 host hook (ROLE6_HOST_TEST) */

/* ---- Test values (HWD 7.4.1, SRS 7.5 IF-01 to IF-04) ------------------- */
static const int ACC_MIN = 350,  ACC_MAX = 3790;   /* IF-01 */
static const int GYR_MIN = 260,  GYR_MAX = 3880;   /* IF-02 */
static const int PRS_MIN = 100,  PRS_MAX = 3990;   /* IF-03 */
static const int SEAT_NONE_CODE = 2048;            /* 1.65 V, no baby seat */
static const int SEAT_BABY_CODE = 814;             /* 0.66 V, baby seat    */
static const inputs::Sample NOMINAL = {{2068, 2068, 3378, SEAT_NONE_CODE}, {2068, SEAT_NONE_CODE}};

/* ---- Simple result log ---------------------------------------------------- */
struct Tc {
    std::string id, title, req, log;
    bool pass = true;
    void note(const char *fmt, ...) __attribute__((format(printf, 2, 3)));
    void check(bool ok, const std::string &what) {
        log += (ok ? "  ok    " : "  FAIL  ") + what + "\n";
        if (!ok) pass = false;
    }
};
void Tc::note(const char *fmt, ...) {
    char buf[256]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    log += std::string("  ") + buf + "\n";
}
static std::string fmt(const char *f, long a = 0, long b = 0, long c = 0) {
    char buf[200]; snprintf(buf, sizeof buf, f, a, b, c); return buf;
}

/* ---- Test rig: two boards, shared output stage, PC main ECU --------------- */
struct Rig {
    Circuit  c;
    uint32_t t = 1000;
    FakeHal  ha{&c, CH_A, &t}, hb{&c, CH_B, &t};
    OutApp   a, b;
    inputs::Sample s = NOMINAL;
    bool     link = true;              /* Role 6 sample pair arrives        */
    Role6Output last{};
    int      forceCmd = -1;            /* fault injection on SWI-04, -1 = off */
    uint32_t armedAt = 0, crashAt = 0, poweredAt = 0;

    void boot(uint8_t cause) {
        ha.cause = hb.cause = cause;
        role6Reset();
        a.init(&ha, CH_A);
        b.init(&hb, CH_B);
    }
    bool armed() const { return a.mode() == MODE_ARMED && b.mode() == MODE_ARMED; }
    bool lamp()  const { return c.lampA || c.lampB; }
    bool fault() const { return a.mode() == MODE_FAULT && b.mode() == MODE_FAULT; }
    bool switchesOff() const {
        return !c.hs[0] && !c.hs[1] && !c.ls[0] && !c.ls[1];
    }
    void tick() {
        ++t;
        ha.autoMain(); hb.autoMain();
        role6Submit(s, armed(), link);
        role6GetOutput(&last);
        if (forceCmd >= 0) { last.fireCmd = (uint8_t)forceCmd; last.fireCmdInv = (uint8_t)~forceCmd; }
        a.step(last); b.step(last);
        c.sample(t);
        if (!armedAt && armed()) armedAt = t;
        if (!crashAt && (a.mode() == MODE_CRASH || b.mode() == MODE_CRASH)) crashAt = t;
    }
    void run(unsigned n) { for (unsigned i = 0; i < n; i++) tick(); }
    /* Cold start: watchdog test, simulated TPS3430 reset, start-up 2.5 s. */
    void powerUp() {
        poweredAt = t;
        ha.marker = hb.marker = 0;
        boot(RST_POWER_ON);
        run(AFS_WDTEST_AT_MS + 2u);
        t += 10;                       /* reset delay of the TPS3430 (model) */
        boot(RST_EXTERNAL);
        run(AFS_STARTUP_MS + 2u);
    }
    bool fired(uint8_t ab) const { return c.firedMs[ab] > 0; }
    size_t crashFrames() const {
        return ha.sent(AFS_CAN_ID_CRASH_A).size() + hb.sent(AFS_CAN_ID_CRASH_B).size();
    }
    /* PC main ECU, rule A-08: both crash frames valid and within 20 ms. */
    bool mainEcuCrashEvent() const {
        auto fa = ha.sent(AFS_CAN_ID_CRASH_A), fb = hb.sent(AFS_CAN_ID_CRASH_B);
        if (fa.empty() || fb.empty()) return false;
        return a05CrashEvent(fa[0].d, fa[0].t, fb[0].d, fb[0].t);
    }
    void crashValues()   { s.a.accel = 2268; s.b.accel = 1668; s.a.pressure = 3500; }
    void noCrashValues() { s.a.accel = 2068; s.b.accel = 2068; s.a.pressure = 3378; }
    void seat(int code)  { s.a.seat = s.b.seat = code; }
};

/* Run until a condition holds; returns elapsed ms or -1. */
template <class F> static long waitFor(Rig &r, F cond, unsigned maxMs) {
    uint32_t t0 = r.t;
    for (unsigned i = 0; i < maxMs; i++) { r.tick(); if (cond()) return (long)(r.t - t0); }
    return -1;
}

/* ========================================================================== */
static void tc01(Tc &tc) {
    const char *names[] = {"accel 1 (A)", "accel 2 (B)", "gyro", "pressure", "all four"};
    for (int k = 0; k < 5; k++) {
        Rig r; r.powerUp();
        if (k == 0 || k == 4) r.s.a.accel = ACC_MIN;
        if (k == 1 || k == 4) r.s.b.accel = ACC_MIN;
        if (k == 2 || k == 4) r.s.a.gyro = GYR_MIN;
        if (k == 3 || k == 4) r.s.a.pressure = PRS_MIN;
        r.run(200);
        bool range = (r.a.role6Faults() & F6_SENSOR_RANGE) != 0;
        tc.check(!range && !r.fired(0) && !r.fired(1) && r.crashFrames() == 0,
                 std::string(names[k]) + " at minimum code: no range fault, no firing, no crash frame");
        tc.note("%s: faults6=0x%02X mode A=%d B=%d", names[k], r.a.role6Faults(), r.a.mode(), r.b.mode());
    }
}
static void tc02(Tc &tc) {
    const char *names[] = {"accel 1 (A)", "accel 2 (B)", "gyro", "pressure", "all four"};
    for (int k = 0; k < 5; k++) {
        Rig r; r.powerUp();
        if (k == 0 || k == 4) r.s.a.accel = ACC_MAX;
        if (k == 1 || k == 4) r.s.b.accel = ACC_MAX;
        if (k == 2 || k == 4) r.s.a.gyro = GYR_MAX;
        if (k == 3 || k == 4) r.s.a.pressure = PRS_MAX;
        r.run(200);
        bool range = (r.a.role6Faults() & F6_SENSOR_RANGE) != 0;
        tc.check(!range && !r.fired(0) && !r.fired(1) && r.crashFrames() == 0,
                 std::string(names[k]) + " at maximum code: no range fault, no firing, no crash frame");
        tc.note("%s: faults6=0x%02X mode A=%d B=%d", names[k], r.a.role6Faults(), r.a.mode(), r.b.mode());
    }
}
static void tc03(Tc &tc) {
    struct C { const char *name; int which; int code; };
    C cases[] = {{"accel 1 min-1", 0, ACC_MIN - 1}, {"accel 1 max+1", 0, ACC_MAX + 1},
                 {"accel 2 min-1", 1, ACC_MIN - 1}, {"accel 2 max+1", 1, ACC_MAX + 1},
                 {"gyro min-1", 2, GYR_MIN - 1},    {"gyro max+1", 2, GYR_MAX + 1},
                 {"pressure min-1", 3, PRS_MIN - 1}, {"pressure max+1", 3, PRS_MAX + 1}};
    for (const C &k : cases) {
        Rig r; r.powerUp();
        bool lampBefore = r.lamp();
        int *p = k.which == 0 ? &r.s.a.accel : k.which == 1 ? &r.s.b.accel : k.which == 2 ? &r.s.a.gyro : &r.s.a.pressure;
        *p = k.code;
        long dt = waitFor(r, [&] { return r.lamp(); }, 200);
        bool range = (r.a.role6Faults() & F6_SENSOR_RANGE) && (r.b.role6Faults() & F6_SENSOR_RANGE);
        tc.check(!lampBefore && range && dt >= 0 && dt <= 100 && !r.fired(0) && !r.fired(1),
                 std::string(k.name) + fmt(": range fault, lamp on after %ld ms (<= 100)", dt));
    }
}
static void tc04(Tc &tc) {
    Rig r; r.powerUp();
    tc.check(r.armed(), "both channels ARMED after start-up");
    r.crashValues(); r.run(50);
    tc.check(r.fired(0) && r.fired(1), "driver and passenger airbag fired");
    tc.note("fired at t=%ld (driver) t=%ld (passenger), crash mode at t=%u",
            r.c.firedAt[0], r.c.firedAt[1], r.crashAt);
}
static void tc05(Tc &tc) {
    Rig r; r.seat(SEAT_BABY_CODE); r.powerUp();
    tc.check(r.armed(), "both channels ARMED with baby seat");
    r.crashValues(); r.run(50);
    tc.check(r.fired(0), "driver airbag fired");
    tc.check(!r.fired(1) && r.c.firedMs[1] == 0, "passenger airbag suppressed (never on)");
    /* Second barrier (Role 7, SWR-05): Role 6 command forced to "both" */
    Rig q; q.seat(SEAT_BABY_CODE); q.powerUp();
    q.forceCmd = BIT_BOTH; q.run(50);
    tc.check(q.fired(0) && !q.fired(1), "Role 6 command forced to both: Role 7 still suppresses passenger");
}
static void tc06(Tc &tc) {
    Rig r; r.powerUp(); r.run(5000);
    tc.check(!r.fired(0) && !r.fired(1), "no firing in 5 s with no-crash values");
    tc.check(r.armed() && !r.lamp(), "still ARMED, lamp off");
}
static void tc07(Tc &tc) {
    /* Minor impact: both channels agree, below threshold (A >= 200, B >= 400). */
    int aDelta[] = {100, 150, 199};
    for (int d : aDelta) {
        Rig r; r.powerUp();
        r.s.a.accel = 2068 + d; r.s.b.accel = 2068 - 2 * d;
        r.run(500);
        tc.check(!r.fired(0) && !r.fired(1) && !r.lamp() && r.armed(),
                 fmt("impact %ld codes (threshold 200): no firing, no fault", d));
    }
}
static void tc08(Tc &tc) {
    Rig r; r.powerUp();
    uint32_t t0 = r.t + 1;             /* first cycle with crash values */
    r.crashValues(); r.run(20);
    long dD = r.c.firedAt[0] - (long)t0 + 1, dP = r.c.firedAt[1] - (long)t0 + 1;
    tc.note("first crash sample at t=%u, criterion met (3 votes) at t=%u", t0, t0 + 2);
    tc.check(dD > 0 && dD <= 10, fmt("driver output on %ld ms after the first crash sample (<= 10)", dD));
    tc.check(dP > 0 && dP <= 10, fmt("passenger output on %ld ms after the first crash sample (<= 10)", dP));
}
static void tc09(Tc &tc) {
    {   /* Toggling input during driving, then crash */
        Rig r; r.powerUp();
        for (int i = 0; i < 100; i++) { r.seat((i / 5) % 2 ? SEAT_BABY_CODE : SEAT_NONE_CODE); r.tick(); }
        tc.check((r.a.safeStates() & SS_02) && r.lamp(), "toggling seat input (5 ms): invalid, SS-02, lamp on");
        r.seat(SEAT_NONE_CODE); r.run(50);
        r.crashValues(); r.run(50);
        tc.check(r.fired(0) && !r.fired(1), "crash after toggling: driver fires, passenger suppressed");
    }
    {   /* Stable change no seat -> baby seat accepted after 20 ms */
        Rig r; r.powerUp();
        r.seat(SEAT_BABY_CODE);
        long dt = waitFor(r, [&] { return r.last.seatState == SEAT_BABY; }, 100);
        tc.check(dt >= 20 && dt <= 22, fmt("stable change accepted after %ld ms (debounce 20 ms)", dt));
        tc.note("SS-02 latched after the change: %s (finding F-02)", (r.a.safeStates() & SS_02) ? "yes" : "no");
    }
}
static void tc10(Tc &tc) {
    struct C { const char *name; int code; };
    C cases[] = {{"open (0 V)", 0}, {"short to 3.3 V", 4095}, {"between bands (1.2 V)", 1490}};
    for (const C &k : cases) {
        Rig r; r.powerUp();
        r.seat(k.code);
        long dt = waitFor(r, [&] { return r.lamp(); }, 200);
        r.run(30);
        tc.check(dt >= 0 && dt <= 100 && (r.a.safeStates() & SS_02) && (r.b.safeStates() & SS_02),
                 std::string(k.name) + fmt(": invalid, SS-02, lamp on after %ld ms", dt));
        r.crashValues(); r.run(50);
        tc.check(r.fired(0) && !r.fired(1), std::string(k.name) + ": crash -> driver only");
        Rig q; q.powerUp(); q.seat(k.code); q.run(30); q.forceCmd = BIT_BOTH; q.run(50);
        tc.check(q.fired(0) && !q.fired(1), std::string(k.name) + ": Role 6 command forced to both -> passenger still locked (SS-02)");
    }
}
static void tc11(Tc &tc) {
    struct C { const char *name; int which; };
    C cases[] = {{"accel 2 stays at rest, accel 1 shows impact", 0},
                 {"pressure rise without acceleration", 1},
                 {"impact with rotation (gyro outside frontal band)", 2}};
    for (const C &k : cases) {
        Rig r; r.powerUp();
        if (k.which == 0) { r.s.a.accel = 2268; r.s.a.pressure = 3500; }
        if (k.which == 1) { r.s.a.pressure = 3600; }
        if (k.which == 2) { r.crashValues(); r.s.a.gyro = 3000; }
        long dt = waitFor(r, [&] { return r.fault(); }, 50);
        r.crashValues(); r.s.a.gyro = 2068; r.run(50);
        tc.check(dt >= 0 && dt <= 10 && (r.a.role6Faults() & F6_PLAUSIBILITY) && !r.fired(0) && !r.fired(1),
                 std::string(k.name) + fmt(": plausibility fault, FAULT after %ld ms, no firing", dt));
    }
}
static void tc12(Tc &tc) {
    {   /* HS switch of the driver airbag stuck on while ARMED */
        Rig r; r.powerUp();
        r.c.stuckHs[AB_DRIVER] = 1;
        long dB = waitFor(r, [&] { return r.b.mode() == MODE_FAULT; }, 50);
        tc.check(dB >= 0 && dB <= 10 && (r.b.ownFaults() & FLT_READBACK),
                 fmt("HS1 stuck on in ARMED: channel B (own switch) detects, FAULT after %ld ms", dB));
        long dA = waitFor(r, [&] { return r.a.mode() == MODE_FAULT; }, 50) + dB;
        tc.check(dA <= 10 + 2 && !r.fired(0),
                 fmt("channel A: FAULT after %ld ms (10 ms lead tolerance AFS_RB_OTHER_LEAD_MS), no firing", dA));
    }
    {   /* LS switch of the passenger airbag stuck on before power-up */
        Rig r; r.c.stuckLs[AB_PASSENGER] = 1; r.powerUp();
        tc.check(r.b.mode() == MODE_FAULT && (r.b.ownFaults() & FLT_SELFTEST) && !r.armedAt,
                 "LS2 stuck on at power-up: HS test of channel B fails, B in FAULT, system never ARMED");
        tc.note("HS test pulse 50 us with LS2 stuck: model shows %ld ms of squib current (1 ms model grid; real pulse < 100 us, HWD 7.6)", r.c.firedMs[1]);
    }
    {   /* Read-back value outside every band (open divider) */
        Rig r; r.powerUp();
        r.c.ovLs[AB_DRIVER] = 1000;
        long dt = waitFor(r, [&] { return r.fault(); }, 50);
        tc.check(dt >= 0 && dt <= 10, fmt("LS1 read-back invalid (code 1000): FAULT after %ld ms", dt));
    }
}
static void tc13(Tc &tc) {
    {   /* Pass: watchdog test, supply test, lamp test, HS test */
        Rig r;
        r.crashValues();               /* crash values during start-up */
        r.poweredAt = r.t; r.ha.marker = r.hb.marker = 0; r.boot(RST_POWER_ON);
        r.run(AFS_WDTEST_AT_MS + 2u);
        tc.check(r.ha.marker == AFS_WDTEST_MARK && r.hb.marker == AFS_WDTEST_MARK,
                 "cold start: watchdog test started, marker set, WDI service stopped");
        r.t += 10; r.boot(RST_EXTERNAL);
        bool lampOnAll = true;
        for (unsigned i = 0; i < AFS_STARTUP_MS - 10u; i++) { r.tick(); lampOnAll &= r.lamp(); }
        tc.check(lampOnAll, "lamp on during the whole start-up (lamp test)");
        tc.check(!r.fired(0) && !r.fired(1) && r.last.fireCmd == 0, "crash values during start-up: no firing");
        r.noCrashValues(); r.run(20);
        tc.check(r.armed() && !r.lamp(), "self-test passed: ARMED, lamp off");
        tc.note("power-on to ARMED (host, without hardware delays): %u ms", r.armedAt - r.poweredAt);
    }
    {   Rig r; r.ha.marker = r.hb.marker = 0; r.boot(RST_POWER_ON);
        r.run(AFS_WDTEST_AT_MS + AFS_WDTEST_MAX_MS + 5u);  /* TPS3430 does not reset */
        tc.check(r.fault() && (r.a.ownFaults() & FLT_SELFTEST), "watchdog does not reset: self-test fault, FAULT");
    }
    {   Rig r; r.ha.sup5 = r.hb.sup5 = 2700; r.powerUp();    /* 4.35 V, below 4.5 V */
        tc.check(r.fault() && !r.armedAt, "5 V supply out of window: self-test fault, never ARMED");
    }
    {   Rig r; r.ha.ref = r.hb.ref = 2300; r.powerUp();      /* LM4040 reference off */
        tc.check(r.fault() && !r.armedAt, "LM4040 reference out of window: never ARMED");
    }
    {   Rig r; r.c.lampBroken = true; r.powerUp();
        tc.check(r.fault() && (r.a.ownFaults() & FLT_LAMP), "warning lamp broken: lamp fault, never ARMED");
    }
}
static void tc14(Tc &tc) {
    Rig r; r.powerUp();
    tc.check(!r.lamp(), "lamp off in ARMED without a fault");
    r.s.a.gyro = GYR_MAX + 50;             /* fault: gyro out of range */
    long dt = waitFor(r, [&] { return r.lamp(); }, 200);
    tc.check(dt >= 0 && dt <= 100, fmt("lamp on %ld ms after the fault (<= 100 ms)", dt));
    r.s.a.gyro = 2068;                     /* sensor back in range */
    bool stayOn = true;
    for (int i = 0; i < 1000; i++) { r.tick(); stayOn &= r.lamp(); }
    tc.check(stayOn, "lamp stays on for 1 s after the value returns (fault stored until power cycle)");
}
static void tc15(Tc &tc) {
    Rig r; r.powerUp();
    r.crashValues(); r.run(60);
    auto fa = r.ha.sent(AFS_CAN_ID_CRASH_A), fb = r.hb.sent(AFS_CAN_ID_CRASH_B);
    tc.check(fa.size() == 3 && fb.size() == 3, fmt("3 crash frames per channel (0x050: %ld, 0x051: %ld)", fa.size(), fb.size()));
    if (fa.empty() || fb.empty()) return;
    long dA = (long)fa[0].t - (long)r.crashAt, dB = (long)fb[0].t - (long)r.crashAt;
    tc.check(dA >= 0 && dA <= 20 && dB >= 0 && dB <= 20,
             fmt("first frame %ld ms (A) and %ld ms (B) after the firing decision (<= 20)", dA, dB));
    tc.check(fa[1].t - fa[0].t == 10 && fa[2].t - fa[1].t == 10, "repeats every 10 ms");
    tc.check(canCheckFrame8(fa[0].d) && canCheckFrame8(fb[0].d), "CRC-8 valid on both frames");
    tc.check((fa[0].d[0] & 0x83) == 0x03 && (fb[0].d[0] & 0x83) == 0x83,
             fmt("content: fired bits 0x03, channel bit A=0 B=1 (B0: 0x%02lX / 0x%02lX)", fa[0].d[0], fb[0].d[0]));
    tc.check(r.mainEcuCrashEvent(), "PC main ECU (A-08): valid crash event");
}
static void tc16(Tc &tc) {
    {   Rig r; r.powerUp(); r.run(3000);
        tc.check(r.crashFrames() == 0 && !r.mainEcuCrashEvent(), "no-crash values 3 s: no crash frame");
    }
    {   Rig r; r.powerUp(); r.s.a.accel = 2068 + 199; r.s.b.accel = 2068 - 398; r.run(3000);
        tc.check(r.crashFrames() == 0, "minor impact 3 s: no crash frame");
    }
}
static void tc17(Tc &tc) {
    /* Range fault (crash-detection fault, SS-04) stored, value then returns.
     * A later crash still fires the airbags (SG-03) but the frame is blocked. */
    Rig r; r.powerUp();
    r.s.a.pressure = PRS_MAX + 1; r.run(5);
    r.s.a.pressure = 3378; r.run(20);
    tc.check((r.a.safeStates() & SS_04) && (r.b.safeStates() & SS_04), "range fault stored: SS-04 active");
    r.crashValues(); r.run(60);
    tc.note("airbags after the crash: driver %s, passenger %s", r.fired(0) ? "fired" : "not fired", r.fired(1) ? "fired" : "not fired");
    tc.check(r.crashFrames() == 0 && !r.mainEcuCrashEvent(), "crash frame blocked on both channels");
    Rig q; q.powerUp(); q.link = false; q.run(5); q.link = true; q.run(20);
    q.crashValues(); q.run(60);
    tc.check(q.crashFrames() == 0, "cross-link loss stored: crash frame blocked");
}
static void tc18(Tc &tc) {
    {   Rig r; r.powerUp(); r.ha.mainEcuAuto = r.hb.mainEcuAuto = false;
        long dt = waitFor(r, [&] { return (r.a.safeStates() & SS_04) && r.lamp(); }, 600);
        tc.check(dt >= 0 && dt <= 300 + 100, fmt("main ECU message missing: CAN fault, SS-04, lamp after %ld ms (timeout 300 + lamp 100)", dt));
        r.crashValues(); r.run(50);
        tc.check(r.fired(0) && r.fired(1), "firing still works with a CAN fault");
    }
    {   Rig r; r.powerUp(); r.ha.mainEcuAuto = r.hb.mainEcuAuto = false;
        for (int i = 0; i < 3; i++) { r.ha.pushMain(1, true); r.hb.pushMain(1, true); r.tick(); }
        r.tick();
        tc.check((r.a.safeStates() & SS_04) && r.lamp(), "3 messages with wrong CRC: CAN fault, lamp on");
    }
    {   Rig r; r.powerUp(); r.ha.mainEcuAuto = r.hb.mainEcuAuto = false;
        for (int i = 0; i < 3; i++) { r.ha.pushMain((uint8_t)i, false, 1); r.hb.pushMain((uint8_t)i, false, 1); r.tick(); }
        r.tick();
        tc.check((r.a.safeStates() & SS_04) && r.lamp(), "3 messages with wrong length (DLC 1): CAN fault, lamp on");
    }
}
static void tc19(Tc &tc) {
    Rig r; r.powerUp();
    r.seat(0); r.run(100);                 /* fault: baby-seat input open */
    for (uint32_t id : {AFS_CAN_ID_STATUS_A, AFS_CAN_ID_STATUS_B}) {
        const FakeHal &h = id == AFS_CAN_ID_STATUS_A ? r.ha : r.hb;
        std::vector<CanMsg> f;            /* frames after the last reset only */
        for (const CanMsg &m : h.sent(id)) if (m.t > r.armedAt - AFS_STARTUP_MS) f.push_back(m);
        bool cycle = true, crc = true, alive = true;
        for (size_t i = 1; i < f.size(); i++) {
            cycle &= (f[i].t - f[i - 1].t) == 10;
            crc   &= canCheckFrame8(f[i].d);
            alive &= f[i].d[6] == ((f[i - 1].d[6] + 1) & 0x0F);
        }
        const uint8_t *d = f.back().d;
        tc.check(f.size() > 200 && cycle, fmt("0x%03lX: %ld frames, all 10 ms apart", id, f.size()));
        tc.check(crc && alive, fmt("0x%03lX: CRC valid, alive counter +1 per frame", id));
        tc.check((d[2] & F6_SEAT_INVALID) && (d[3] & 0x10) && (d[4] & SS_02) && d[5] == AFS_SW_VERSION,
                 fmt("0x%03lX: fault status in frame (B2 seat invalid, B3 lamp, B4 SS-02, B5 SW 0x%02lX)", id, d[5]));
    }
}
static void tc20(Tc &tc) {
    {   Rig r; r.powerUp(); r.s.a.pressure = 3600;          /* plausibility -> SS-01 */
        long dt = waitFor(r, [&] { return r.fault() && r.switchesOff(); }, 50);
        tc.check(dt >= 0 && dt <= 10 && (r.a.safeStates() & SS_01), fmt("SS-01 (plausibility): FAULT, outputs locked after %ld ms (<= 10)", dt));
    }
    {   Rig r; r.powerUp(); r.seat(0);
        long dt = waitFor(r, [&] { return (r.a.safeStates() & SS_02) && (r.b.safeStates() & SS_02); }, 50);
        tc.check(dt >= 0 && dt <= 10, fmt("SS-02 (seat invalid): passenger locked after %ld ms (<= 10)", dt));
    }
    {   Rig r; r.powerUp(); r.s.b.accel = ACC_MIN - 1;
        long dt = waitFor(r, [&] { return (r.a.safeStates() & SS_03) && r.lamp(); }, 150);
        tc.check(dt >= 0 && dt <= 100 && r.armed(), fmt("SS-03 (range): degraded, lamp after %ld ms, still ARMED", dt));
    }
    {   Rig r; r.powerUp(); r.s.a.gyro = GYR_MAX + 1;
        long dt = waitFor(r, [&] { return (r.a.safeStates() & SS_04) && (r.b.safeStates() & SS_04); }, 50);
        tc.check(dt >= 0 && dt <= 10, fmt("SS-04 (crash-detection fault): crash frame blocked after %ld ms", dt));
    }
    {   Rig r; r.powerUp(); r.ha.mainEcuAuto = r.hb.mainEcuAuto = false;
        uint32_t lastMsg = r.ha.lastMain;
        long dt = waitFor(r, [&] { return (r.a.safeStates() & SS_04) && r.lamp(); }, 600);
        tc.check(dt >= 0, fmt("SS-04 (CAN fault): SS-04 and lamp %ld ms after the last valid message (timeout 300 ms)", (long)(r.t - lastMsg)));
    }
}
static void tc21(Tc &tc) {
    {   /* Main loop stops: no WDI pulses any more */
        Rig r; r.powerUp(); r.run(20);
        uint32_t lastWdi = r.ha.wdiTimes.back();
        r.t += 20;                         /* loop blocked for 20 ms */
        tc.check(r.t - lastWdi > 9, fmt("loop stopped: no WDI pulse for %ld ms (> 9.35 ms TPS3430 window: reset)", r.t - lastWdi));
        r.tick();
        tc.check((r.a.ownFaults() & FLT_FLOW_WDG) && (r.b.ownFaults() & FLT_FLOW_WDG), "first cycle after the stop: flow fault (cycle time > 3 ms)");
        r.tick();
        tc.check(r.fault() && r.switchesOff(), "second cycle: FAULT, outputs off");
        size_t n = r.ha.wdiPulses; r.run(100);
        tc.check(r.ha.wdiPulses == n, "after the fault the watchdog is never served again (reset is forced)");
    }
    {   /* Interval of the WDI service in normal operation */
        Rig r; r.powerUp(); r.run(200);
        auto &w = r.ha.wdiTimes; bool okGap = true;
        for (size_t i = w.size() - 30; i < w.size(); i++) okGap &= (w[i] - w[i - 1]) >= 3 && (w[i] - w[i - 1]) <= 9;
        tc.check(okGap, "WDI served every 5 ms (inside the 2.22 to 9.35 ms window)");
    }
}
static void tc22(Tc &tc) {
    {   Rig r; r.powerUp(); corruptStateForTest(); r.run(10);
        r.crashValues(); r.run(50);
        tc.check(!r.fired(0) && !r.fired(1) && (r.a.role6Faults() & F6_MEMORY), "Role 6 state word corrupted: memory fault, no firing");
    }
    {   Rig r; r.powerUp(); r.a.testCorruptFired(); r.run(5);
        tc.check(r.a.mode() == MODE_FAULT && (r.a.ownFaults() & FLT_MEMORY) && !r.fired(0), "Role 7 fired mask corrupted (channel A): FLT_MEMORY, FAULT");
    }
}
static void tc23(Tc &tc) {
    const char *seatN[] = {"none", "baby", "invalid"};
    const char *faultN[] = {"no fault", "range", "plausibility"};
    int pass = 0, total = 0;
    for (int seat = 0; seat < 3; seat++)
        for (int crash = 0; crash < 2; crash++)
            for (int f = 0; f < 3; f++) {
                Rig r; r.powerUp();
                r.seat(seat == 0 ? SEAT_NONE_CODE : seat == 1 ? SEAT_BABY_CODE : 0);
                r.run(30);
                if (crash) r.crashValues();
                if (f == 1) r.s.a.gyro = GYR_MAX + 1;
                if (f == 2) r.s.a.pressure = crash ? 3378 : 3600;
                r.run(60);
                bool expD = crash && f == 0;
                bool expP = expD && seat == 0;
                bool ok = r.fired(0) == expD && r.fired(1) == expP;
                total++; pass += ok;
                tc.log += std::string(ok ? "  ok    " : "  FAIL  ") + "seat " + seatN[seat] + ", " +
                          (crash ? "crash" : "no crash") + ", " + faultN[f] + ": driver " +
                          (r.fired(0) ? "fired" : "off") + ", passenger " + (r.fired(1) ? "fired" : "off") + "\n";
                if (!ok) tc.pass = false;
            }
    tc.note("%d of %d combinations as expected", pass, total);
}
static void tc24(Tc &tc) {
    struct C { const char *name; int which; int code; };
    C lines[] = {{"accel 1 line open", 0, 0}, {"accel 1 short to 3.3 V", 0, 4095},
                 {"accel 2 line open", 1, 0}, {"accel 2 short to 3.3 V", 1, 4095},
                 {"gyro line open", 2, 0},    {"gyro short to 3.3 V", 2, 4095},
                 {"pressure line open", 3, 0}, {"pressure short to 3.3 V", 3, 4095}};
    for (const C &k : lines) {
        Rig r; r.powerUp();
        int *p = k.which == 0 ? &r.s.a.accel : k.which == 1 ? &r.s.b.accel : k.which == 2 ? &r.s.a.gyro : &r.s.a.pressure;
        *p = k.code; r.run(100);
        tc.check((r.a.role6Faults() & F6_SENSOR_RANGE) && r.lamp() && !r.fired(0) && !r.fired(1) && r.crashFrames() == 0,
                 std::string(k.name) + ": range fault, lamp, no firing, no crash frame");
    }
    {   Rig r; r.powerUp(); r.seat(0); r.run(50);
        tc.check(r.a.safeStates() & SS_02, "seat line open: SS-02");
        r.seat(4095); r.run(50);
        tc.check(r.a.safeStates() & SS_02, "seat line short: SS-02");
    }
    {   Rig r; r.powerUp(); r.ha.mainEcuAuto = r.hb.mainEcuAuto = false;
        for (int i = 0; i < 3; i++) { r.ha.pushMain(5, false); r.hb.pushMain(5, false); r.tick(); }  /* alive frozen */
        r.tick();
        tc.check((r.a.safeStates() & SS_04) && r.lamp(), "CAN message with frozen alive counter: CAN fault, lamp");
    }
    {   Rig r; r.powerUp(); r.link = false;
        long dt = waitFor(r, [&] { return r.lamp(); }, 50);
        tc.check(dt >= 0 && (r.a.role6Faults() & F6_CROSSLINK), fmt("cross link between the boards lost: fault, lamp after %ld ms", dt));
    }
}

/* ========================================================================== */
int main(int argc, char **argv) {
    const char *outDir = argc > 1 ? argv[1] : "results";
    struct Def { const char *id, *title, *req; void (*fn)(Tc &); };
    Def defs[] = {
        {"TC-01", "All sensors at minimum value", "SR-08", tc01},
        {"TC-02", "All sensors at maximum value", "SR-08", tc02},
        {"TC-03", "Sensor below minimum / above maximum: fault and lamp", "SR-08, SR-12, SR-13", tc03},
        {"TC-04", "Crash, no baby seat: both airbags fire", "SR-01, SR-02", tc04},
        {"TC-05", "Crash, baby seat: driver fires, passenger suppressed", "SR-02, SR-04", tc05},
        {"TC-06", "No-crash values: no firing", "SR-03", tc06},
        {"TC-07", "Minor impact below threshold: no firing", "SR-03", tc07},
        {"TC-08", "Time from crash values to firing output", "SR-07", tc08},
        {"TC-09", "Baby-seat input toggles: debounce, suppression", "SR-04, SR-05", tc09},
        {"TC-10", "Baby-seat input open / shorted: invalid", "SR-04, SR-06, SR-12", tc10},
        {"TC-11", "One sensor disagrees: plausibility fault", "SR-09", tc11},
        {"TC-12", "Output read-back differs from command", "SR-10", tc12},
        {"TC-13", "Power-on self-test passes and fails", "SR-11", tc13},
        {"TC-14", "Warning lamp timing and persistence", "SR-12, SR-13", tc14},
        {"TC-15", "Crash frame after firing: content and time", "SR-14", tc15},
        {"TC-16", "No crash frame without crash", "SR-15", tc16},
        {"TC-17", "Crash-detection fault: crash frame blocked", "SR-15", tc17},
        {"TC-18", "CAN message invalid or missing", "SR-16", tc18},
        {"TC-19", "Status frame: content and cycle time", "SR-17", tc19},
        {"TC-20", "Safe state per fault type SS-01 to SS-04", "SR-18", tc20},
        {"TC-21", "Watchdog: main loop stops", "SR-19", tc21},
        {"TC-22", "Corrupt safety variable (system level)", "SR-20", tc22},
        {"TC-23", "Matrix: baby seat x crash x fault", "SR-02, SR-03, SR-04, SR-18", tc23},
        {"TC-24", "Fault injection: sensor line, seat line, CAN", "SR-06, SR-08, SR-09, SR-16, SR-18", tc24},
    };
    std::string summary = "Role 8 system and integration tests (host simulation)\n"
                          "Code: Role 6 SWI6 v0.3, Role 7 SWD-OUT v0.5 (SW 0x04). Cycle 1 ms.\n\n";
    int passed = 0, n = 0;
    for (const Def &d : defs) {
        Tc tc; tc.id = d.id; tc.title = d.title; tc.req = d.req;
        d.fn(tc);
        n++; passed += tc.pass;
        std::string line = tc.id + "  " + (tc.pass ? "PASS" : "FAIL") + "  " + tc.title + " (" + tc.req + ")";
        puts(line.c_str());
        summary += line + "\n";
        std::string path = std::string(outDir) + "/evidence/" + tc.id + "_host.txt";
        if (FILE *f = fopen(path.c_str(), "w")) {
            fprintf(f, "%s  %s\nRequirement: %s\nVerdict: %s\n\n%s", tc.id.c_str(), tc.title.c_str(),
                    tc.req.c_str(), tc.pass ? "PASS" : "FAIL", tc.log.c_str());
            fclose(f);
        }
    }
    char tail[80]; snprintf(tail, sizeof tail, "\n%d of %d test cases passed\n", passed, n);
    summary += tail; fputs(tail, stdout);
    std::string path = std::string(outDir) + "/system_test_results.txt";
    if (FILE *f = fopen(path.c_str(), "w")) { fputs(summary.c_str(), f); fclose(f); }
    return passed == n ? 0 : 1;
}
