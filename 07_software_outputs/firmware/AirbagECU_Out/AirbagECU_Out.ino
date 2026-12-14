/* ==========================================================================
 * Airbag ECU - Role 7 (SWD-OUT): outputs, CAN and operating modes
 * Target : Arduino Due (SAM3X8E). Same code on both boards:
 *          Due 1 = channel A (low-side switches), Due 2 = channel B
 *          (high-side switches). Set AFS_CHANNEL below before upload.
 * Library: due_can (collin80), Arduino Library Manager
 * File   : AirbagECU_Out.ino  (HAL for the Due, 1 ms loop, demo commands)
 *
 * Demo stub for Role 6 (Serial Monitor, 115200 baud). Replaced by the
 * real role6GetOutput() of Role 6 (same signature):
 *   d / p / a  crash command driver / passenger / both (held 20 ms)
 *   b          baby seat on/off          i  seat input invalid
 *   r          sensor range fault        l  plausibility fault
 *   x          one corrupted command     s  print status
 * ========================================================================== */
#include <due_can.h>
#include "afs_config.h"
#include "afs_types.h"
#include "out_app.h"

#define AFS_CHANNEL  CH_A        /* CH_A for Due 1, CH_B for Due 2 */

/* Read-back ADC pins per channel (HWD 7.7) */
#if AFS_CHANNEL == CH_A
static const uint8_t PIN_RB_HS[AB_COUNT] = {A5, A7};
static const uint8_t PIN_RB_LS[AB_COUNT] = {A6, A8};
static const uint8_t PIN_RB_LAMP         = A9;
static const uint8_t PIN_REF             = A11;   /* LM4040 2.048 V       */
static const uint8_t PIN_SUP_5V          = A3;    /* 5 V supply, 10k/10k  */
static const uint8_t PIN_SUP_FIRE        = A4;    /* firing supply        */
#else
static const uint8_t PIN_RB_HS[AB_COUNT] = {A3, A5};
static const uint8_t PIN_RB_LS[AB_COUNT] = {A4, A6};
static const uint8_t PIN_RB_LAMP         = A7;
static const uint8_t PIN_REF             = A9;
static const uint8_t PIN_SUP_5V          = A1;
static const uint8_t PIN_SUP_FIRE        = A2;
#endif

class DueHal : public AfsHal {
public:
    uint32_t nowMs() override             { return millis(); }
    void     delayUs(uint16_t us) override { delayMicroseconds(us); }
    void     setSwitch(uint8_t ab, bool on) override {
        digitalWrite(ab == AB_DRIVER ? PIN_SW_DRIVER : PIN_SW_PASSENGER, on ? HIGH : LOW);
    }
    void     setLamp(bool on) override     { digitalWrite(PIN_LAMP, on ? HIGH : LOW); }
    void     pulseWdi() override {          /* TPS3430 reacts to the falling  */
        digitalWrite(PIN_WDI, HIGH);        /* edge, pulse >= 50 ns (HWD 7.8) */
        delayMicroseconds(1);
        digitalWrite(PIN_WDI, LOW);
    }
    void     kickInternalWdt() override    { watchdogReset(); }
    uint16_t adcRbHs(uint8_t ab) override  { return (uint16_t)analogRead(PIN_RB_HS[ab]); }
    uint16_t adcRbLs(uint8_t ab) override  { return (uint16_t)analogRead(PIN_RB_LS[ab]); }
    uint16_t adcRbLamp() override          { return (uint16_t)analogRead(PIN_RB_LAMP); }
    bool canSend(uint32_t id, const uint8_t *d, uint8_t len) override {
        CAN_FRAME f;
        f.id = id; f.extended = false; f.length = len; f.priority = 0;
        for (uint8_t i = 0; i < len; i++) { f.data.bytes[i] = d[i]; }
        return Can0.sendFrame(f);
    }
    bool canReceive(uint32_t *id, uint8_t *d, uint8_t *len) override {
        if (Can0.available() == 0) { return false; }
        CAN_FRAME f;
        Can0.read(f);
        *id = f.id; *len = f.length;
        for (uint8_t i = 0; i < 8; i++) { d[i] = f.data.bytes[i]; }
        return true;
    }
    /* SAM3X reset controller: RSTTYP 0 general, 1 backup, 2 watchdog,
     * 3 software, 4 user (NRST pin, driven by TPS3430 WDO / TPS3809). */
    uint8_t resetCause() override {
        uint32_t t = (RSTC->RSTC_SR & RSTC_SR_RSTTYP_Msk) >> RSTC_SR_RSTTYP_Pos;
        if (t == 4u) { return RST_EXTERNAL; }
        if (t == 2u) { return RST_INT_WDT; }
        if (t == 3u) { return RST_SOFTWARE; }
        return RST_POWER_ON;
    }
    /* General purpose backup register: survives a reset, lost at power off */
    uint32_t readMarker() override         { return GPBR->SYS_GPBR[0]; }
    void     writeMarker(uint32_t v) override { GPBR->SYS_GPBR[0] = v; }
    uint16_t adcRef() override             { return (uint16_t)analogRead(PIN_REF); }
    uint16_t adcSupply5V() override        { return (uint16_t)analogRead(PIN_SUP_5V); }
    uint16_t adcFiringSupply() override    { return (uint16_t)analogRead(PIN_SUP_FIRE); }
};

static DueHal g_hal;
static OutApp g_app;

/* ---- Demo stub for the Role 6 interface (weak: Role 6 overrides) ------ */
static uint8_t g_cmd = 0, g_hold = 0, g_seat = SEAT_NONE, g_f6 = 0;
static bool    g_corrupt = false;

__attribute__((weak)) void role6GetOutput(Role6Output *o)
{
    o->fireCmd    = g_cmd;
    o->fireCmdInv = (uint8_t)~g_cmd;
    o->seatState  = g_seat;
    o->faults6    = g_f6;
    if (g_corrupt) { o->fireCmdInv = g_cmd; g_corrupt = false; }
}

/* Keep the SAM3X internal watchdog: the core switches it off in a weak
 * watchdogSetup(). This empty version stops that (HWD 7.8). */
void watchdogSetup(void) {}

static void printStatus()
{
    static const char *names[] = {"STARTUP", "ARMED", "CRASH", "FAULT"};
    uint8_t m = (uint8_t)g_app.mode();
    Serial.print(AFS_CHANNEL == CH_A ? "ch A " : "ch B ");
    Serial.print("mode=");       Serial.print(m < 4 ? names[m] : "?");
    Serial.print(" own=0x");     Serial.print(g_app.ownFaults(), HEX);
    Serial.print(" f6=0x");      Serial.print(g_app.role6Faults(), HEX);
    Serial.print(" SS=0x");      Serial.print(g_app.safeStates(), HEX);
    Serial.print(" lamp=");      Serial.print(g_app.lampOn() ? "ON" : "off");
    Serial.print(" fired=0x");   Serial.println(g_app.firedMask(), HEX);
}

void setup()
{
    /* TPS3430: first falling edge on WDI within 9.35 ms after the reset
     * delay (HWD v0.7 7.8). Serve it at once, before the slow init.   */
    pinMode(PIN_WDI, OUTPUT);
    g_hal.pulseWdi();
    uint32_t tWdi = millis();

    /* Outputs low before pinMode: no glitch at start (lamp: pull-up) */
    digitalWrite(PIN_SW_DRIVER, LOW);    pinMode(PIN_SW_DRIVER, OUTPUT);
    digitalWrite(PIN_SW_PASSENGER, LOW); pinMode(PIN_SW_PASSENGER, OUTPUT);
    digitalWrite(PIN_LAMP, HIGH);        pinMode(PIN_LAMP, OUTPUT);
    analogReadResolution(12);

    Serial.begin(115200);
    Can0.begin(CAN_BPS_500K);
    Can0.watchFor(AFS_CAN_ID_MAIN_ECU);
    watchdogEnable(AFS_INT_WDT_MS);
    /* Second service only outside the closed window (> 2.22 ms). The app
     * then serves every 5 ms, counted from its init (WatchdogHandler).  */
    if ((millis() - tWdi) >= AFS_WD_MIN_GAP_MS) {
        g_hal.pulseWdi();
    }
    g_app.init(&g_hal, AFS_CHANNEL);
    Serial.println("Airbag ECU Role 7 started");
}

void loop()
{
    static uint32_t last = 0;
    uint32_t now = millis();
    if ((now - last) >= AFS_CYCLE_MS) {
        last = now;
        Role6Output o;
        role6GetOutput(&o);
        g_app.step(o);
        if (g_hold > 0) { g_hold--; }
        if (g_hold == 0) { g_cmd = 0; }
    }
    if (Serial.available()) {
        switch (Serial.read()) {
        case 'd': g_cmd = BIT_DRIVER;    g_hold = 20; break;
        case 'p': g_cmd = BIT_PASSENGER; g_hold = 20; break;
        case 'a': g_cmd = BIT_BOTH;      g_hold = 20; break;
        case 'b': g_seat = (g_seat == SEAT_BABY) ? SEAT_NONE : SEAT_BABY; break;
        case 'i': g_seat = SEAT_INVALID;   break;
        case 'r': g_f6 |= F6_SENSOR_RANGE; break;
        case 'l': g_f6 |= F6_PLAUSIBILITY; break;
        case 'x': g_corrupt = true;        break;
        case 's': printStatus();           break;
        default: break;
        }
    }
}
