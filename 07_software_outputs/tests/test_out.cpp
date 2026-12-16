/* ==========================================================================
 * File   : test_out.cpp
 * Purpose: Module tests MT-07-01..39 for Role 7 (SWM-06..SWM-11).
 *          Part of TC-25 (module tests with coverage) and TC-22 (memory).
 *          Runs on a PC with the FakeHal circuit model. Writes reports.
 * ========================================================================== */
#include <cstdio>
#include <string>
#include <vector>
#include <functional>
#include "fake_hal.h"
#include "out_app.h"

struct Result { std::string id, sr, desc; bool pass; std::string note; };
static std::vector<Result> g_res;
static bool g_ok;
static std::string g_note;

#define CHECK(c) do { if (!(c)) { g_ok = false; if (g_note.empty()) \
    g_note = std::string("failed: ") + #c + " (line " + std::to_string(__LINE__) + ")"; } } while (0)

static void MT(const char *id, const char *sr, const char *desc, std::function<void()> fn)
{
    g_ok = true; g_note.clear();
    fn();
    g_res.push_back({id, sr, desc, g_ok, g_note});
    std::printf("%-9s %-4s %s\n", id, g_ok ? "PASS" : "FAIL", desc);
    if (!g_ok) std::printf("          %s\n", g_note.c_str());
}

static Role6Output r6(uint8_t cmd = 0, uint8_t seat = SEAT_NONE, uint8_t f6 = 0)
{
    Role6Output o; o.fireCmd = cmd; o.fireCmdInv = (uint8_t)~cmd; o.seatState = seat; o.faults6 = f6;
    return o;
}
static Role6Output r6bad(uint8_t cmd)
{
    Role6Output o = r6(cmd); o.fireCmdInv = cmd; return o;
}

/* One channel on the circuit. The other channel's switches are set by hand. */
struct Fx {
    Circuit  c;
    uint32_t t = 1000;
    FakeHal  hal;
    OutApp   app;
    explicit Fx(uint8_t ch = CH_A, bool cold = false) : hal(&c, ch, &t) {
        if (cold) { hal.cause = RST_POWER_ON; hal.marker = 0u; }
        app.init(&hal, ch);
    }
    void run(int n, Role6Output o = r6()) {
        for (int i = 0; i < n; i++) { t++; hal.autoMain(); app.step(o); c.sample(t); }
    }
    void toArmed() { run((int)AFS_STARTUP_MS + 2); }
    bool ownOn() const {
        return hal.ch == CH_A ? (c.ls[0] || c.ls[1]) : (c.hs[0] || c.hs[1]);
    }
    bool ownOn(uint8_t ab) const { return hal.ch == CH_A ? c.ls[ab] : c.hs[ab]; }
};

/* Both channels on one circuit (2oo2). */
struct Dual {
    Circuit  c;
    uint32_t t = 1000;
    FakeHal  ha, hb;
    OutApp   a, b;
    Dual() : ha(&c, CH_A, &t), hb(&c, CH_B, &t) { a.init(&ha, CH_A); b.init(&hb, CH_B); }
    void run(int n, Role6Output oa = r6(), Role6Output ob = r6()) {
        for (int i = 0; i < n; i++) {
            t++; ha.autoMain(); hb.autoMain();
            a.step(oa); b.step(ob); c.sample(t);
        }
    }
};

int main()
{
    std::printf("Role 7 module tests (SWM-06..SWM-11), pulse %u ms\n\n", (unsigned)AFS_FIRE_PULSE_MS);

    /* ===== SWM-10 modes and self-test ================================== */
    MT("MT-07-01", "SR-11", "Power-up: STARTUP, own switches off, lamp on", [] {
        Fx f;
        CHECK(f.app.mode() == MODE_STARTUP);
        CHECK(!f.ownOn());
        CHECK(f.c.lampA);
        f.run(10);
        CHECK(f.app.mode() == MODE_STARTUP && !f.ownOn() && f.c.lampA);
    });
    MT("MT-07-02", "SR-11", "Channel A: ARMED after 2500 ms start-up, lamp off", [] {
        Fx f;
        f.run((int)AFS_STARTUP_MS - 1);
        CHECK(f.app.mode() == MODE_STARTUP);
        f.run(2);
        CHECK(f.app.mode() == MODE_ARMED);
        CHECK(!f.c.lampA);
        CHECK(f.app.ownFaults() == 0 && f.app.safeStates() == 0);
    });
    MT("MT-07-03", "SR-18", "Transition table: 16 mode pairs as SWA 7.5", [] {
        const bool e[4][4] = {{0,1,0,1},{0,0,1,1},{0,0,0,1},{0,0,0,0}};
        for (int a = 0; a < 4; a++) for (int b = 0; b < 4; b++)
            CHECK(ModeManager::allowed((AfsMode)a, (AfsMode)b) == e[a][b]);
        CHECK(!ModeManager::allowed((AfsMode)7, MODE_FAULT));
    });
    MT("MT-07-04", "SR-18", "FAULT latched; CRASH leaves only to FAULT", [] {
        ModeManager m; m.init(0);
        CHECK(m.request(MODE_ARMED, 1) && m.request(MODE_CRASH, 2));
        CHECK(!m.request(MODE_ARMED, 3));
        CHECK(m.request(MODE_FAULT, 4));
        CHECK(!m.request(MODE_STARTUP, 5) && !m.request(MODE_ARMED, 5));
        CHECK(m.mode() == MODE_FAULT && m.timeInMode(9) == 5);
    });
    MT("MT-07-05", "SR-11", "Channel B: HS test of both airbags (50 us) passes, then ARMED", [] {
        Fx f(CH_B);
        f.run((int)AFS_HS_TEST_AT_MS + 15);
        CHECK(f.hal.lastDelayUs == AFS_HS_TEST_US);
        CHECK(f.app.ownFaults() == 0);
        CHECK(!f.ownOn());
        CHECK(f.c.firedAt[0] < 0 && f.c.firedAt[1] < 0);
        f.toArmed();
        CHECK(f.app.mode() == MODE_ARMED);
    });
    MT("MT-07-06", "SR-11", "Channel B: HS does not close in the test -> self-test fault, FAULT", [] {
        Fx f(CH_B);
        f.c.stuckHs[1] = 0;
        f.run((int)AFS_HS_TEST_AT_MS + 15);
        CHECK(f.app.ownFaults() & FLT_SELFTEST);
        CHECK(f.app.mode() == MODE_FAULT);
        f.toArmed();
        CHECK(f.app.mode() == MODE_FAULT && f.c.lampB);
    });
    MT("MT-07-07", "SR-10, SR-11", "Channel B: HS test finds LS stuck on (channel A) -> FAULT", [] {
        Fx f(CH_B);
        f.c.stuckLs[0] = 1;
        f.run((int)AFS_HS_TEST_AT_MS + 15);
        CHECK(f.app.ownFaults() & FLT_SELFTEST);
        CHECK(f.app.mode() == MODE_FAULT);
        CHECK(!f.c.hs[0] && !f.c.hs[1]);
    });
    MT("MT-07-08", "SR-11", "Lamp test fails (lamp broken) -> lamp + self-test fault, FAULT", [] {
        Fx f;
        f.c.lampBroken = true;
        f.run(2);
        CHECK((f.app.ownFaults() & FLT_LAMP) == 0);
        f.run(1);
        CHECK(f.app.ownFaults() & FLT_LAMP);
        CHECK(f.app.ownFaults() & FLT_SELFTEST);
        f.run(1);
        CHECK(f.app.mode() == MODE_FAULT);
    });

    /* ===== SWM-06 firing ================================================ */
    MT("MT-07-09", "SR-01, SR-07", "Channel A: driver command 2 cycles -> LS1 on, CRASH, <= 2 ms", [] {
        Fx f; f.toArmed();
        uint32_t t0 = f.t + 1;
        f.run(1, r6(BIT_DRIVER));
        CHECK(!f.ownOn());
        f.run(1, r6(BIT_DRIVER));
        CHECK(f.c.ls[0] && !f.c.ls[1]);
        CHECK(f.app.mode() == MODE_CRASH);
        CHECK(f.t - t0 <= 2);
        CHECK(f.app.firedMask() == BIT_DRIVER);
    });
    MT("MT-07-10", "SR-03", "Single or changing commands (glitch) do not fire", [] {
        Fx f; f.toArmed();
        f.run(1, r6(BIT_DRIVER)); f.run(1, r6());
        f.run(1, r6(BIT_DRIVER)); f.run(1, r6(BIT_PASSENGER));
        f.run(1, r6(BIT_BOTH));   f.run(1, r6(BIT_DRIVER));
        CHECK(!f.ownOn());
        CHECK(f.app.mode() == MODE_ARMED);
    });
    MT("MT-07-11", "SR-07", "Pulse length as set, then off; CRASH latched, no 2nd firing", [] {
        Fx f; f.toArmed();
        f.c.hs[0] = true;                               /* channel B fires too */
        f.run(2, r6(BIT_DRIVER));
        f.run((int)AFS_FIRE_PULSE_MS - 1);
        CHECK(f.c.ls[0]);
        f.run(1);
        CHECK(!f.ownOn());
        CHECK(f.app.mode() == MODE_CRASH);
        CHECK(f.app.ownFaults() == 0);                  /* confirmed: FIRED seen */
        f.c.hs[0] = false;
        f.run(50, r6(BIT_BOTH));
        CHECK(!f.ownOn() && f.app.mode() == MODE_CRASH && f.c.lampA);
    });
    MT("MT-07-12", "SR-02, SR-04, SR-06", "Baby seat: passenger never on; invalid > 100 ms -> SS-02 latched", [] {
        Fx f; f.toArmed();
        f.run(5, r6(BIT_PASSENGER, SEAT_BABY));
        CHECK(!f.ownOn() && f.app.mode() == MODE_ARMED && !f.c.lampA);
        Fx g; g.toArmed();
        g.run(2, r6(0, SEAT_INVALID));
        CHECK(g.c.lampA && (g.app.safeStates() & SS_02));         /* SS-02 at once */
        g.run(1, r6(0, SEAT_NONE));                                  /* not latched yet */
        CHECK((g.app.safeStates() & SS_02) == 0);
        g.run(2, r6(0, SEAT_INVALID));
        g.run((int)AFS_SEAT_LATCH_MS, r6(0, SEAT_INVALID));
        CHECK(g.app.safeStates() & SS_02);                          /* latched */
        CHECK(g.app.mode() == MODE_ARMED);
        g.run(2, r6(BIT_BOTH, SEAT_NONE));              /* SS-02 stays locked */
        CHECK(g.c.ls[0] && !g.c.ls[1]);
    });
    MT("MT-07-13", "SR-18, SR-20", "Corrupted command: 1 ignored, 3 -> FAULT; never fires", [] {
        Fx f; f.toArmed();
        f.run(2, r6bad(BIT_BOTH)); f.run(1, r6());
        CHECK(!f.ownOn() && f.app.ownFaults() == 0);
        f.run(3, r6bad(BIT_BOTH));
        CHECK(f.app.ownFaults() & FLT_INPUT_INTEG);
        CHECK(f.app.mode() == MODE_FAULT && !f.ownOn() && f.c.lampA);
    });

    /* ===== SWM-07 read-back ============================================ */
    MT("MT-07-14", "SR-10", "Read-back classes at the band limits (HWD 7.6 codes)", [] {
        CHECK(OutputReadback::classify(0, 0) == AB_OFF);
        CHECK(OutputReadback::classify(600, 600) == AB_OFF);
        CHECK(OutputReadback::classify(601, 0) == AB_INVALID);
        CHECK(OutputReadback::classify(2200, 1200) == AB_HS_ONLY);
        CHECK(OutputReadback::classify(2199, 1650) == AB_INVALID);
        CHECK(OutputReadback::classify(2700, 2100) == AB_HS_ONLY);
        CHECK(OutputReadback::classify(2700, 2101) == AB_INVALID);
        CHECK(OutputReadback::classify(2700, 1199) == AB_INVALID);
        CHECK(OutputReadback::classify(2700, 124) == AB_FIRED);
        CHECK(OutputReadback::classify(0, 1650) == AB_INVALID);
        CHECK(OutputReadback::classify(4095, 4095) == AB_INVALID);
    });
    MT("MT-07-15", "SR-10", "Channel A: airbag FIRED with own LS off (LS stuck) -> FAULT at once", [] {
        Fx f; f.toArmed();
        f.c.stuckLs[1] = 1; f.c.hs[1] = true;
        f.run(1);
        CHECK(f.app.ownFaults() & FLT_READBACK);
        CHECK(f.app.mode() == MODE_FAULT && f.c.lampA);
    });
    MT("MT-07-16", "SR-03, SR-10", "Channel A: other channel HS on alone: 10 ms tolerated, then FAULT", [] {
        Fx f; f.toArmed();
        f.c.hs[0] = true;
        f.run((int)AFS_RB_OTHER_LEAD_MS + 1);
        CHECK(f.app.mode() == MODE_ARMED);
        f.run(1);
        CHECK(f.app.ownFaults() & FLT_READBACK);
        CHECK(f.app.mode() == MODE_FAULT && !f.ownOn());
    });
    MT("MT-07-17", "SR-01, SR-07", "Channel A follows channel B within 10 ms: fires, no fault", [] {
        Fx f; f.toArmed();
        f.c.hs[0] = true;
        f.run(5);
        f.run(2, r6(BIT_DRIVER));
        CHECK(f.app.mode() == MODE_CRASH);
        CHECK(f.c.fired(0));
        CHECK(f.app.ownFaults() == 0);
    });
    MT("MT-07-18", "SR-10", "Channel B: own HS stuck on in ARMED -> FAULT after 2 cycles", [] {
        Fx f(CH_B); f.toArmed();
        f.c.stuckHs[0] = 1;
        f.run(1);
        CHECK(f.app.mode() == MODE_ARMED);
        f.run(1);
        CHECK(f.app.ownFaults() & FLT_READBACK);
        CHECK(f.app.mode() == MODE_FAULT && !f.c.hs[0] && !f.c.hs[1]);
    });
    MT("MT-07-19", "SR-10", "Invalid read-back value: 1 cycle ignored, 2 cycles -> FAULT", [] {
        Fx f; f.toArmed();
        f.c.ovHs[0] = 1500; f.run(1); f.c.ovHs[0] = -1; f.run(1);
        CHECK(f.app.mode() == MODE_ARMED);
        f.c.ovLs[1] = 3000; f.run(2);
        CHECK(f.app.mode() == MODE_FAULT);
    });
    MT("MT-07-20", "SR-10", "Channel A fires, channel B never closes -> not confirmed, SS-03", [] {
        Fx f; f.toArmed();
        f.run(2, r6(BIT_DRIVER));
        f.run((int)AFS_FIRE_PULSE_MS + 1);
        CHECK(f.app.ownFaults() & FLT_FIRE_NOT_CONF);
        CHECK(f.app.safeStates() & SS_03);
        CHECK(f.app.mode() == MODE_CRASH && f.c.lampA);
        CHECK(f.c.firedAt[0] < 0);                      /* 2oo2: nothing fired */
    });
    MT("MT-07-21", "SR-10", "Channel B: own HS does not close during pulse -> not confirmed", [] {
        Fx f(CH_B); f.toArmed();
        f.c.stuckHs[0] = 0; f.c.ls[0] = true;
        f.run(2, r6(BIT_DRIVER));
        f.run((int)AFS_FIRE_PULSE_MS + 1);
        CHECK(f.app.ownFaults() & FLT_FIRE_NOT_CONF);
        CHECK(f.app.mode() == MODE_CRASH);
    });
    MT("MT-07-22", "SR-04", "CRASH: other channel drives passenger HS, A suppresses: no fault", [] {
        Fx f; f.toArmed();
        f.c.hs[0] = true; f.c.hs[1] = true;             /* B fires both */
        f.run(2, r6(BIT_BOTH, SEAT_BABY));
        CHECK(f.c.ls[0] && !f.c.ls[1]);
        f.run(50);
        CHECK(f.app.ownFaults() == 0);
        CHECK(f.app.mode() == MODE_CRASH);
        CHECK(f.c.firedAt[1] < 0);
    });

    /* ===== SWM-11 fault manager ======================================== */
    MT("MT-07-23", "SR-18", "Fault to safe state mapping as SCD 7.6", [] {
        struct { uint8_t own, f6, ss; } tab[] = {
            {FLT_READBACK, 0, SS_01}, {FLT_FLOW_WDG, 0, SS_01}, {FLT_INPUT_INTEG, 0, SS_01},
            {FLT_MEMORY, 0, SS_01}, {FLT_SELFTEST, 0, SS_01}, {FLT_LAMP, 0, SS_03},
            {FLT_FIRE_NOT_CONF, 0, SS_03}, {0, F6_PLAUSIBILITY, SS_01 | SS_04},
            {0, F6_MEMORY, SS_01}, {0, F6_SEAT_INVALID, SS_02},
            {0, F6_SENSOR_RANGE, SS_03}, {0, F6_CROSSLINK, SS_03}, {0, 0, 0} };
        for (auto &r : tab) {
            FaultManager fm; fm.init(); fm.addOwn(r.own); fm.addRole6(r.f6);
            CHECK(fm.safeStates() == r.ss);
            CHECK(fm.lampRequest() == (r.ss != 0));
        }
        FaultManager fm; fm.init(); fm.setCanFault(true);
        CHECK(fm.safeStates() == SS_04 && fm.lampRequest() && !fm.firingInhibited());
        fm.setCanFault(false);
        CHECK(fm.safeStates() == 0);
        fm.addOwn(FLT_CAN_RX);                          /* CAN bit is never latched */
        CHECK(fm.own() == 0);
    });
    MT("MT-07-24", "SR-12, SR-18", "Plausibility fault: outputs off + FAULT + lamp in same cycle", [] {
        Fx f; f.toArmed();
        f.c.hs[0] = true;
        f.run(2, r6(BIT_DRIVER));
        CHECK(f.c.fired(0));
        f.run(1, r6(0, SEAT_NONE, F6_PLAUSIBILITY));
        CHECK(!f.ownOn() && !f.c.fired(0));
        CHECK(f.app.mode() == MODE_FAULT && f.c.lampA);
    });
    MT("MT-07-25", "SR-12, SR-14, SR-15", "F-04: stored range fault, later crash: fires and sends crash frame", [] {
        Fx f; f.toArmed();
        f.run(3, r6(0, SEAT_NONE, F6_SENSOR_RANGE));
        CHECK(f.c.lampA && f.app.mode() == MODE_ARMED);
        CHECK((f.app.safeStates() & SS_04) == 0);
        f.run(20);                                       /* fault stored, sensor back */
        f.hal.tx.clear();
        f.c.hs[0] = true;
        f.run(2, r6(BIT_DRIVER));
        CHECK(f.c.fired(0));
        f.run(25);
        auto v = f.hal.sent(AFS_CAN_ID_CRASH_A);
        CHECK(v.size() == 3);
        CHECK(!v.empty() && canCheckFrame8(v[0].d) && (v[0].d[0] & BIT_DRIVER) && (v[0].d[2] & F6_SENSOR_RANGE));
        Fx g; g.toArmed();                               /* cross-link loss: same */
        g.run(3, r6(0, SEAT_NONE, F6_CROSSLINK));
        g.c.hs[0] = true; g.run(2, r6(BIT_DRIVER)); g.run(1);
        CHECK(g.hal.sent(AFS_CAN_ID_CRASH_A).size() == 1);
    });
    MT("MT-07-26", "SR-20", "Corrupt mode / fault store -> FLT_MEMORY, FAULT (TC-22)", [] {
        Fx f; f.toArmed();
        f.app.modes().testCorrupt();
        f.run(1, r6(BIT_BOTH));
        CHECK(f.app.ownFaults() & FLT_MEMORY);
        CHECK(f.app.mode() == MODE_FAULT && !f.ownOn() && f.app.modes().integrityOk());
        Fx g; g.toArmed();
        g.app.faults().testCorrupt();
        g.run(1);
        CHECK(g.app.ownFaults() & FLT_MEMORY);
        CHECK(g.app.mode() == MODE_FAULT);
    });

    /* ===== SWM-09 CAN =================================================== */
    MT("MT-07-27", "SR-16, SR-17", "CRC-8 SAE J1850 check value 0x4B", [] {
        const uint8_t s[] = {'1','2','3','4','5','6','7','8','9'};
        CHECK(afsCrc8(s, 9) == 0x4B);
    });
    MT("MT-07-28", "SR-17", "Status frame 0x052/0x053 every 10 ms, alive +1, CRC, content", [] {
        for (uint8_t ch = CH_A; ch <= CH_B; ch++) {
            Fx f(ch); f.toArmed(); f.hal.tx.clear();
            f.run(100, r6(0, SEAT_BABY));
            auto v = f.hal.sent(canIdStatus(ch));
            CHECK(v.size() == 10);
            CHECK(canIdStatus(ch) == (ch == CH_A ? 0x052u : 0x053u));
            for (size_t i = 0; i < v.size(); i++) {
                CHECK(v[i].len == 8 && canCheckFrame8(v[i].d));
                CHECK((v[i].d[0] & 0x0F) == MODE_ARMED && (v[i].d[0] >> 7) == ch);
                CHECK((v[i].d[3] & 0x03) == SEAT_BABY && (v[i].d[3] & 0x20));
                CHECK(v[i].d[5] == AFS_SW_VERSION);
                if (i) { CHECK(v[i].t - v[i-1].t == 10);
                         CHECK(v[i].d[6] == ((v[i-1].d[6] + 1) & 0x0F)); }
            }
            uint8_t d[8]; std::memcpy(d, v[0].d, 8); d[2] ^= 1;
            CHECK(!canCheckFrame8(d));
        }
    });
    MT("MT-07-29", "SR-14", "Crash frame 0x050 at decision cycle, 3 frames 10 ms apart", [] {
        Fx f; f.toArmed(); f.hal.tx.clear();
        f.c.hs[0] = true;
        f.run(2, r6(BIT_DRIVER, SEAT_BABY));
        uint32_t tDec = f.t;
        f.run(30);
        auto v = f.hal.sent(AFS_CAN_ID_CRASH_A);
        CHECK(v.size() == 3);
        CHECK(v.size() == 3 && v[0].t == tDec && v[1].t == tDec + 10 && v[2].t == tDec + 20);
        CHECK(v.size() == 3 && canCheckFrame8(v[0].d) && v[0].d[0] == (BIT_DRIVER | 0x04));
        CHECK(v.size() == 3 && v[1].d[6] == 1 && v[2].d[6] == 2);
        Fx g(CH_B); g.toArmed(); g.c.ls[0] = true; g.run(2, r6(BIT_DRIVER));
        auto w = g.hal.sent(AFS_CAN_ID_CRASH_B);
        CHECK(w.size() == 1 && (w[0].d[0] & 0x80));
    });
    MT("MT-07-30", "SR-15", "No crash frame without crash; blocked by plausibility fault", [] {
        Fx f; f.toArmed(); f.hal.tx.clear();
        f.run(1000);
        CHECK(f.hal.sent(AFS_CAN_ID_CRASH_A).empty());
        Fx g; g.toArmed(); g.hal.tx.clear();
        g.run(5, r6(BIT_DRIVER, SEAT_NONE, F6_PLAUSIBILITY));
        CHECK(g.hal.sent(AFS_CAN_ID_CRASH_A).empty() && !g.ownOn());
    });
    MT("MT-07-31", "SR-16", "Main ECU missing 300 ms: CAN fault, lamp, SS-04; firing still works", [] {
        Fx f; f.toArmed();
        f.hal.mainEcuAuto = false;
        uint32_t tLast = f.hal.lastMain;
        f.run((int)(tLast + AFS_CAN_RX_TIMEOUT_MS - f.t));
        CHECK((f.app.ownFaults() & FLT_CAN_RX) == 0);
        f.run(2);
        CHECK(f.app.ownFaults() & FLT_CAN_RX);
        CHECK(f.c.lampA && (f.app.safeStates() & SS_04) && f.app.mode() == MODE_ARMED);
        f.hal.mainEcuAuto = true; f.hal.lastMain = 0;
        f.run(2);                                       /* lamp follows next cycle */
        CHECK((f.app.ownFaults() & FLT_CAN_RX) == 0 && !f.c.lampA);
        f.hal.mainEcuAuto = false;
        f.run(400);
        f.c.hs[0] = true;
        f.run(2, r6(BIT_DRIVER));
        CHECK(f.c.fired(0));
    });
    MT("MT-07-32", "SR-16", "RX checks: DLC, CRC, alive, range, foreign ID; 3 bad -> fault", [] {
        CanRxMonitor m; m.init(0);
        uint8_t d[8] = {0};
        d[0] = 0; d[1] = afsCrc8(d, 1);
        CHECK(m.onFrame(0x100, d, 2, 1));
        d[0] = 1; d[1] = afsCrc8(d, 1);
        CHECK(m.onFrame(0x100, d, 2, 2));
        CHECK(!m.onFrame(0x100, d, 2, 3));            /* repeated alive */
        d[0] = 2; d[1] = afsCrc8(d, 1);
        CHECK(m.onFrame(0x100, d, 2, 4));             /* re-sync */
        CHECK(!m.onFrame(0x052, d, 8, 5));            /* other node: ignored */
        CHECK(!m.faulty(5));
        d[0] = 3; d[1] = afsCrc8(d, 1);
        CHECK(!m.onFrame(0x100, d, 8, 6));            /* wrong DLC */
        d[1] ^= 0xFF;
        CHECK(!m.onFrame(0x100, d, 2, 7));            /* CRC */
        d[0] = 0x13; d[1] = afsCrc8(d, 1);
        CHECK(!m.onFrame(0x100, d, 2, 8));            /* alive out of range */
        CHECK(m.faulty(8));
    });
    MT("MT-07-33", "SR-16", "RX bounded: max 4 messages read per cycle", [] {
        Fx f; f.toArmed(); f.hal.mainEcuAuto = false; f.hal.rx.clear();
        for (int i = 0; i < 6; i++) f.hal.pushMain((uint8_t)i, false, 2, 0x123);
        f.run(1);
        CHECK(f.hal.rx.size() == 2);
        f.run(1);
        CHECK(f.hal.rx.empty());
    });

    /* ===== SWM-08 watchdog ============================================== */
    MT("MT-07-34", "SR-19", "Watchdog serviced every 5th cycle (5 ms, inside 2.22..9.35 ms)", [] {
        Fx f; f.toArmed();
        size_t n0 = f.hal.wdiTimes.size();
        f.run(100);
        CHECK(f.hal.wdiTimes.size() - n0 == 20);
        for (size_t i = n0 + 1; i < f.hal.wdiTimes.size(); i++)
            CHECK(f.hal.wdiTimes[i] - f.hal.wdiTimes[i - 1] == 5);
        CHECK(f.hal.intKicks == f.hal.wdiPulses);
    });
    MT("MT-07-35", "SR-19", "Wrong checkpoint order or missing checkpoint: no service, latched", [] {
        Circuit c; uint32_t t = 0; FakeHal h(&c, CH_A, &t);
        WatchdogHandler w; w.init(&h, 0);
        for (uint32_t k = 1; k <= 5; k++) {
            w.beginCycle(k); w.reach(CP_INPUT); w.reach(CP_MODE); w.reach(CP_OUTPUT); w.reach(CP_CAN);
            CHECK(w.endCycle(k) == (k == 5));
        }
        w.beginCycle(6); w.reach(CP_INPUT); w.reach(CP_OUTPUT); w.reach(CP_MODE); w.reach(CP_CAN);
        CHECK(!w.endCycle(6) && w.faulty());
        for (uint32_t k = 7; k <= 12; k++) {
            w.beginCycle(k); w.reach(CP_INPUT); w.reach(CP_MODE); w.reach(CP_OUTPUT); w.reach(CP_CAN);
            CHECK(!w.endCycle(k));
        }
        CHECK(h.wdiPulses == 1);
        WatchdogHandler w2; w2.init(&h, 0);
        w2.beginCycle(1); w2.reach(CP_INPUT);
        CHECK(!w2.endCycle(1) && w2.faulty());
    });
    MT("MT-07-36", "SR-19", "Cycle overrun (4 ms) -> flow fault, FAULT, no more service", [] {
        Fx f; f.toArmed();
        f.t += 4; f.run(1);
        CHECK(f.app.ownFaults() & FLT_FLOW_WDG);
        uint32_t n = f.hal.wdiPulses;
        f.run(1);
        CHECK(f.app.mode() == MODE_FAULT);
        f.run(50);
        CHECK(f.hal.wdiPulses == n && !f.ownOn());
    });

    /* ===== Both channels together (2oo2) ================================ */
    MT("MT-07-37", "SR-01, SR-02", "2 boards: both command crash -> both airbags fire, 2 crash frames", [] {
        Dual d;
        d.run((int)AFS_STARTUP_MS + 2);
        CHECK(d.a.mode() == MODE_ARMED && d.b.mode() == MODE_ARMED);
        CHECK(d.a.ownFaults() == 0 && d.b.ownFaults() == 0);
        d.run(2, r6(BIT_BOTH), r6(BIT_BOTH));
        CHECK(d.c.fired(0) && d.c.fired(1));
        d.run((int)AFS_FIRE_PULSE_MS + 25);
        CHECK(d.c.firedMs[0] >= (long)AFS_FIRE_PULSE_MS && !d.c.fired(0));
        CHECK(d.a.ownFaults() == 0 && d.b.ownFaults() == 0);
        CHECK(d.ha.sent(0x050).size() == 3 && d.hb.sent(0x051).size() == 3);
    });
    MT("MT-07-38", "SR-03", "2 boards: only channel A decides crash -> no airbag fires (2oo2)", [] {
        Dual d;
        d.run((int)AFS_STARTUP_MS + 2);
        d.run(2, r6(BIT_BOTH), r6());
        d.run((int)AFS_FIRE_PULSE_MS + 5, r6(BIT_BOTH), r6());
        CHECK(d.c.firedAt[0] < 0 && d.c.firedAt[1] < 0);
        CHECK(d.a.ownFaults() & FLT_FIRE_NOT_CONF);
        CHECK(d.b.mode() == MODE_ARMED);
    });
    MT("MT-07-39", "SR-04, SR-01", "2 boards: baby seat -> driver fires, passenger never", [] {
        Dual d;
        d.run((int)AFS_STARTUP_MS + 2);
        d.run(2, r6(BIT_BOTH, SEAT_BABY), r6(BIT_BOTH, SEAT_BABY));
        d.run(20);
        CHECK(d.c.firedAt[0] >= 0 && d.c.firedAt[1] < 0);
        CHECK(d.a.ownFaults() == 0 && d.b.ownFaults() == 0);
    });

    MT("MT-07-40", "SR-03", "Output driver: empty firing mask switches nothing", [] {
        Circuit c; uint32_t t = 0; FakeHal h(&c, CH_A, &t);
        OutputDriver d; d.init(&h);
        d.startPulse(0x00u, 0);
        CHECK(!c.ls[0] && !c.ls[1] && !d.pulseActive());
        CHECK(!d.updatePulse(1));
        d.startPulse(0xFCu, 0);                           /* bits outside 0..1 */
        CHECK(!c.ls[0] && !c.ls[1]);
    });

    MT("MT-07-41", "SR-19", "Watchdog served every 5 ms also in STARTUP (HS test included)", [] {
        Fx f(CH_B);
        uint32_t t0 = f.t;
        f.run(100);
        CHECK(!f.hal.wdiTimes.empty() && f.hal.wdiTimes[0] - t0 <= 9);   /* tWDU min 9.35 ms */
        for (size_t i = 1; i < f.hal.wdiTimes.size(); i++) {
            uint32_t gap = f.hal.wdiTimes[i] - f.hal.wdiTimes[i - 1];
            CHECK(gap > 2 && gap < 10);              /* window 2.22 .. 9.35 ms */
        }
        CHECK(f.hal.wdiTimes.size() == 20);
        CHECK(f.app.mode() == MODE_STARTUP && f.app.ownFaults() == 0);
    });
    MT("MT-07-42", "SR-15", "A-05: crash event only if 0x050 and 0x051 agree within 20 ms", [] {
        uint8_t a[8], b[8], bad[8];
        CrashData ca = {CH_A, BIT_DRIVER, 0, 0, 0}, cb = {CH_B, BIT_BOTH, 0, 0, 0};
        canPackCrash(ca, 0, a); canPackCrash(cb, 0, b);
        CHECK(a05CrashEvent(a, 100, b, 100));
        CHECK(a05CrashEvent(a, 100, b, 120));        /* 20 ms apart: OK */
        CHECK(!a05CrashEvent(a, 100, b, 121));       /* too far apart   */
        CHECK(!a05CrashEvent(a, 100, a, 100));       /* both from A     */
        CHECK(!a05CrashEvent(b, 100, b, 100));       /* both from B     */
        std::memcpy(bad, b, 8); bad[1] ^= 1;
        CHECK(!a05CrashEvent(a, 100, bad, 100));     /* CRC wrong       */
        CrashData c0 = {CH_B, 0, 1, 0, 0}; canPackCrash(c0, 0, bad);
        CHECK(!a05CrashEvent(a, 100, bad, 100));     /* B reports no firing */
        CHECK(!a05CrashEvent(bad, 100, b, 100));
    });

    /* ===== SR-11 v0.5: watchdog and supply test at power-on ============= */
    MT("MT-07-43", "SR-11", "Cold start: watchdog test sets marker and stops WDI service", [] {
        Fx f(CH_A, true);
        CHECK(f.app.wdTestState() == WDT_PENDING);
        f.run((int)AFS_WDTEST_AT_MS - 1);
        CHECK(f.hal.marker == 0u);
        f.run(1);
        CHECK(f.hal.marker == AFS_WDTEST_MARK && f.app.wdTestState() == WDT_ACTIVE);
        size_t n = f.hal.wdiTimes.size();
        uint32_t k = f.hal.intKicks;
        f.run((int)AFS_WDTEST_MAX_MS);
        CHECK(f.hal.wdiTimes.size() == n);            /* TPS3430 not served */
        CHECK(f.hal.intKicks > k);                    /* internal WDT still served */
        CHECK(f.app.ownFaults() == 0 && !f.ownOn() && f.c.lampA);
    });
    MT("MT-07-44", "SR-11", "Start after watchdog reset (marker + external reset): passed", [] {
        Fx f(CH_A);
        CHECK(f.app.wdTestState() == WDT_DONE && f.hal.marker == 0u);
        f.toArmed();
        CHECK(f.app.mode() == MODE_ARMED && f.app.ownFaults() == 0);
    });
    MT("MT-07-45", "SR-11", "No reset within 20 ms -> watchdog test failed, FAULT, service again", [] {
        Fx f(CH_B, true);
        f.run((int)(AFS_WDTEST_AT_MS + AFS_WDTEST_MAX_MS) + 1);
        CHECK(f.app.ownFaults() & FLT_SELFTEST);
        CHECK(f.hal.marker == 0u);
        size_t n = f.hal.wdiTimes.size();
        f.run(1);
        CHECK(f.app.mode() == MODE_FAULT);
        f.run(20);
        CHECK(f.hal.wdiTimes.size() > n);             /* service resumed */
        CHECK(!f.ownOn() && f.c.lampB);
    });
    MT("MT-07-46", "SR-11", "Marker set but reset from internal WDT / power-on -> test failed", [] {
        for (uint8_t cause : {RST_INT_WDT, RST_POWER_ON, RST_SOFTWARE}) {
            Fx f(CH_A); f.hal.cause = cause; f.hal.marker = AFS_WDTEST_MARK;
            f.app.init(&f.hal, CH_A);
            CHECK(f.app.ownFaults() & FLT_SELFTEST);
            CHECK(f.hal.marker == 0u);
            f.toArmed();
            CHECK(f.app.mode() == MODE_FAULT);
        }
    });
    MT("MT-07-47", "SR-11", "Supply test: LM4040 reference, 5 V, firing supply at window limits", [] {
        struct { uint16_t r, s, fs; bool ok; } tab[] = {
            {2541, 3102, 2950, true}, {REF_CODE_MIN, SUP5V_CODE_MIN, FIRE_CODE_MIN, true},
            {REF_CODE_MAX, SUP5V_CODE_MAX, FIRE_CODE_MAX, true},
            {REF_CODE_MIN - 1, 3102, 2950, false}, {REF_CODE_MAX + 1, 3102, 2950, false},
            {2541, SUP5V_CODE_MIN - 1, 2950, false}, {2541, SUP5V_CODE_MAX + 1, 2950, false},
            {2541, 3102, FIRE_CODE_MIN - 1, false}, {2541, 3102, FIRE_CODE_MAX + 1, false} };
        for (auto &r : tab) {
            Fx f; f.hal.ref = r.r; f.hal.sup5 = r.s; f.hal.supFire = r.fs;
            f.run((int)AFS_SUPPLY_TEST_AT_MS + 1);
            CHECK(((f.app.ownFaults() & FLT_SELFTEST) == 0) == r.ok);
            f.toArmed();
            CHECK((f.app.mode() == MODE_ARMED) == r.ok);
        }
    });
    MT("MT-07-48", "SR-11", "2 boards, cold start: both run the test, then pass after reset", [] {
        Dual d;
        d.ha.cause = d.hb.cause = RST_POWER_ON; d.ha.marker = d.hb.marker = 0u;
        d.a.init(&d.ha, CH_A); d.b.init(&d.hb, CH_B);
        d.run((int)AFS_WDTEST_AT_MS + 2);
        CHECK(d.ha.marker == AFS_WDTEST_MARK && d.hb.marker == AFS_WDTEST_MARK);
        /* the TPS3430 resets both controllers: simulate the next start */
        d.ha.cause = d.hb.cause = RST_EXTERNAL;
        d.a.init(&d.ha, CH_A); d.b.init(&d.hb, CH_B);
        d.run((int)AFS_STARTUP_MS + 2);
        CHECK(d.a.mode() == MODE_ARMED && d.b.mode() == MODE_ARMED);
        CHECK(d.a.ownFaults() == 0 && d.b.ownFaults() == 0);
    });

    MT("MT-07-49", "SR-20, SR-10", "Robustness: other corrupt copies, long faults, counter limits", [] {
        Fx a; a.toArmed(); a.app.modes().testCorruptEntry(true);  a.run(1);
        CHECK((a.app.ownFaults() & FLT_MEMORY) && a.app.mode() == MODE_FAULT);
        Fx b; b.toArmed(); b.app.modes().testCorruptEntry(false); b.run(1);
        CHECK(b.app.ownFaults() & FLT_MEMORY);
        Fx c; c.toArmed(); c.app.faults().testCorruptOwn();        c.run(1);
        CHECK(c.app.ownFaults() & FLT_MEMORY);
        Fx d; d.toArmed(); d.app.testCorruptFired();               d.run(1, r6(BIT_BOTH));
        CHECK((d.app.ownFaults() & FLT_MEMORY) && !d.ownOn());
        /* faults that last > 255 cycles: counters stop at 255, state stays safe */
        Fx e; e.toArmed(); e.run(300, r6bad(BIT_BOTH));
        CHECK(e.app.mode() == MODE_FAULT && !e.ownOn());
        Fx g; g.toArmed(); g.c.ovHs[0] = 1500; g.c.lampBroken = true; g.run(300);
        CHECK(g.app.mode() == MODE_FAULT && (g.app.ownFaults() & FLT_LAMP));
        Fx h; h.toArmed(); h.hal.mainEcuAuto = false;
        for (int i = 0; i < 300; i++) { h.hal.pushMain(0, true); h.run(1); }
        CHECK(h.app.ownFaults() & FLT_CAN_RX);
        /* lamp commanded off, node between the bands (line fault) */
        Fx l; l.toArmed(); l.c.ovLamp = 1000; l.run(3);
        CHECK(l.app.ownFaults() & FLT_LAMP);
        /* A-08 check: frame A with bad CRC, frame A without firing */
        uint8_t fa[8], fb[8];
        CrashData ca = {CH_A, BIT_DRIVER, 0, 0, 0}, cb = {CH_B, BIT_DRIVER, 0, 0, 0}, cz = {CH_A, 0, 0, 0, 0};
        canPackCrash(ca, 0, fa); canPackCrash(cb, 0, fb);
        fa[2] ^= 1;  CHECK(!a05CrashEvent(fa, 0, fb, 0));
        canPackCrash(cz, 0, fa); CHECK(!a05CrashEvent(fa, 0, fb, 0));
    });
    MT("MT-07-50", "SR-01, SR-10", "2 boards: channel B decides first, channel A follows in 3 ms", [] {
        Dual d;
        d.run((int)AFS_STARTUP_MS + 2);
        d.run(2, r6(), r6(BIT_DRIVER));               /* B fires first: HS only */
        CHECK(d.c.hs[0] && !d.c.fired(0));
        d.run(1, r6(BIT_DRIVER), r6());
        d.run(1, r6(BIT_DRIVER), r6());
        CHECK(d.c.fired(0));
        d.run((int)AFS_FIRE_PULSE_MS + 5);
        CHECK(d.a.ownFaults() == 0 && d.b.ownFaults() == 0);
    });

    MT("MT-07-51", "SR-04, SR-05, SR-06", "F-02: seat change while driving (20 ms invalid) is not latched", [] {
        Fx f; f.toArmed();
        f.run(10, r6(0, SEAT_BABY));                     /* baby seat fitted */
        f.run(21, r6(0, SEAT_INVALID, F6_SEAT_INVALID)); /* role 6 debounces the change */
        CHECK(f.c.lampA);                                /* lamp during the change */
        f.run(2, r6(0, SEAT_NONE));                      /* stable: no baby seat */
        CHECK((f.app.safeStates() & SS_02) == 0 && !f.c.lampA);
        f.c.hs[0] = f.c.hs[1] = true;
        f.run(2, r6(BIT_BOTH, SEAT_NONE));
        CHECK(f.c.ls[0] && f.c.ls[1]);                   /* passenger available again */
        /* toggling input: invalid for > 100 ms -> latched */
        Fx g; g.toArmed();
        for (int i = 0; i < 8; i++) { g.run(15, r6(0, SEAT_INVALID, F6_SEAT_INVALID)); g.run(1, r6(0, SEAT_INVALID)); }
        CHECK(g.app.safeStates() & SS_02);
    });
    MT("MT-07-52", "SR-14, SR-15", "F-04 with 2 boards: range fault stored, crash -> A-08 crash event", [] {
        Dual d;
        d.run((int)AFS_STARTUP_MS + 2);
        d.run(5, r6(0, SEAT_NONE, F6_SENSOR_RANGE), r6(0, SEAT_NONE, F6_SENSOR_RANGE));
        d.run(50);
        d.run(2, r6(BIT_BOTH), r6(BIT_BOTH));
        auto a = d.ha.sent(AFS_CAN_ID_CRASH_A); auto b = d.hb.sent(AFS_CAN_ID_CRASH_B);
        CHECK(!a.empty() && !b.empty());
        CHECK(!a.empty() && !b.empty() && a05CrashEvent(a[0].d, a[0].t, b[0].d, b[0].t));
        Dual e;                                          /* plausibility: blocked */
        e.run((int)AFS_STARTUP_MS + 2);
        e.run(2, r6(BIT_BOTH, SEAT_NONE, F6_PLAUSIBILITY), r6(BIT_BOTH, SEAT_NONE, F6_PLAUSIBILITY));
        e.run(30);
        CHECK(e.ha.sent(AFS_CAN_ID_CRASH_A).empty() && e.hb.sent(AFS_CAN_ID_CRASH_B).empty());
        CHECK(e.c.firedAt[0] < 0);
    });

    MT("MT-07-53", "SR-06, SR-15", "Seat fault flag alone; plausibility fault after a crash stops repeats", [] {
        Fx f; f.toArmed();
        f.run(2, r6(0, SEAT_NONE, F6_SEAT_INVALID));     /* flag only, state 0 */
        CHECK(f.c.lampA && (f.app.safeStates() & SS_02));   /* SS-02 live */
        f.run(2, r6(BIT_PASSENGER, SEAT_NONE, F6_SEAT_INVALID));
        CHECK(!f.c.ls[1]);                               /* passenger off */
        Fx g; g.toArmed(); g.hal.tx.clear();
        g.c.hs[0] = true; g.run(2, r6(BIT_DRIVER));      /* crash frame 1 sent */
        g.run(30, r6(0, SEAT_NONE, F6_PLAUSIBILITY));    /* repeats blocked */
        CHECK(g.hal.sent(AFS_CAN_ID_CRASH_A).size() == 1);
    });

    /* ---- Summary and report files -------------------------------------- */
    int pass = 0;
    for (auto &r : g_res) if (r.pass) pass++;
    std::printf("\n%d of %zu module tests passed\n", pass, g_res.size());
    FILE *md = std::fopen("results/module_test_report.md", "w");
    FILE *tsv = std::fopen("results/module_test_results.tsv", "w");
    if (md && tsv) {
        std::fprintf(md, "# Role 7 module test report (TC-25, TC-22)\n\n");
        std::fprintf(md, "Software version 0x%02X, fire pulse %u ms. PC, g++, FakeHal circuit model.  \n",
                     AFS_SW_VERSION, (unsigned)AFS_FIRE_PULSE_MS);
        std::fprintf(md, "Result: **%d of %zu passed**\n\n| ID | SR | Test | Result |\n|---|---|---|---|\n",
                     pass, g_res.size());
        std::fprintf(tsv, "id\tsr\tdescription\tresult\tnote\n");
        for (auto &r : g_res) {
            std::fprintf(md, "| %s | %s | %s | %s |\n", r.id.c_str(), r.sr.c_str(), r.desc.c_str(),
                         r.pass ? "PASS" : "FAIL");
            std::fprintf(tsv, "%s\t%s\t%s\t%s\t%s\n", r.id.c_str(), r.sr.c_str(), r.desc.c_str(),
                         r.pass ? "PASS" : "FAIL", r.note.c_str());
        }
    }
    if (md) std::fclose(md);
    if (tsv) std::fclose(tsv);
    return pass == (int)g_res.size() ? 0 : 1;
}
