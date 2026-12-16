/* ==========================================================================
 * Role 7 cyclic part
 * File   : out_app.cpp
 *
 * Cycle order, checked by SWM-08 (SWR-08):
 *   CP 1  check firing command of Role 6, baby seat, Role 6 fault flags
 *   (first) memory check of protected variables (SWR-13)
 *   CP 2  mode logic (SWM-10)
 *   CP 3  read-back (SWM-07), safe state (SWM-11), warning lamp (SWM-06)
 *   CP 4  CAN receive and send (SWM-09)
 *   end   watchdog service every 5th good cycle
 * ========================================================================== */
#include "out_app.h"
#include "afs_config.h"

void OutApp::init(AfsHal *hal, uint8_t channel)
{
    m_hal = hal;
    m_ch  = (channel == CH_B) ? CH_B : CH_A;
    uint32_t now = hal->nowMs();
    m_modes.init(now);
    m_faults.init();
    m_out.init(hal);                       /* switches off, lamp on */
    m_rb.init(hal, m_ch);
    m_wd.init(hal, now);
    m_canRx.init(now);
    m_fired.set(0u);
    m_inputBadCnt   = 0u;
    m_lastCmd       = 0u;
    m_confirmCnt    = 0u;
    m_psgSuppressed = true;
    m_seatInvalidNow   = false;
    m_seatInvalidSince = now;
    m_hsTested[AB_DRIVER]    = false;
    m_hsTested[AB_PASSENGER] = false;
    m_supplyTested  = false;
    m_wdTestStart   = now;
    /* Watchdog test result from the previous start (SR-11, SWR-07). */
    if (hal->readMarker() == AFS_WDTEST_MARK) {
        hal->writeMarker(0u);
        m_wdTest = WDT_DONE;
        if (hal->resetCause() != RST_EXTERNAL) {
            m_faults.addOwn(FLT_SELFTEST);  /* reset came from elsewhere */
        }
    } else {
        m_wdTest = WDT_PENDING;             /* cold start: test to do     */
    }
    m_statusAlive   = 0u;
    m_crashAlive    = 0u;
    m_lastStatusMs  = now;
    m_crashLeft     = 0u;
    m_nextCrashMs   = now;
}

void OutApp::step(const Role6Output &in)
{
    uint32_t now = m_hal->nowMs();
    m_wd.beginCycle(now);

    /* ---- Memory check first, before any write to the protected data ----- */
    if (!m_modes.integrityOk() || !m_fired.ok() || !m_faults.integrityOk()) {
        if (!m_faults.integrityOk()) {
            m_faults.init();                 /* rebuild a valid fault store */
        }
        m_faults.addOwn(FLT_MEMORY);                               /* SWR-13 */
    }

    /* ---- CP 1: input from Role 6 ---------------------------------------- */
    uint8_t cmd = 0u;
    if ((uint8_t)(in.fireCmd ^ in.fireCmdInv) == 0xFFu) {          /* SWI-04 */
        m_inputBadCnt = 0u;
        cmd = (uint8_t)(in.fireCmd & BIT_BOTH);
    } else {
        if (m_inputBadCnt < 0xFFu) { m_inputBadCnt++; }
        if (m_inputBadCnt >= AFS_INPUT_BAD_LIMIT) {
            m_faults.addOwn(FLT_INPUT_INTEG);
        }
    }
    m_faults.addRole6((uint8_t)(in.faults6 & (uint8_t)~F6_SEAT_INVALID)); /* SWI-07 */
    uint8_t seat = (in.seatState <= SEAT_INVALID) ? in.seatState : SEAT_INVALID;
    /* F-02: invalid seat = passenger off + lamp at once; latch SS-02 only
     * if it lasts longer than AFS_SEAT_LATCH_MS. */
    bool seatInvalid = (seat == SEAT_INVALID) || ((in.faults6 & F6_SEAT_INVALID) != 0u);
    if (seatInvalid) {
        if (!m_seatInvalidNow) {
            m_seatInvalidNow   = true;
            m_seatInvalidSince = now;
        } else if ((now - m_seatInvalidSince) > AFS_SEAT_LATCH_MS) {
            m_faults.addRole6(F6_SEAT_INVALID);                     /* SS-02 */
        } else {
            /* within the debounce time of a seat change */
        }
    } else {
        m_seatInvalidNow = false;
    }
    /* SR-04, SWR-05: passenger only with valid "no baby seat" (2nd check
     * after SWM-03; SS-02 lock from the fault manager). */
    m_psgSuppressed = (seat != SEAT_NONE) || m_seatInvalidNow || m_faults.passengerLocked();
    if (m_psgSuppressed) {
        cmd &= (uint8_t)~BIT_PASSENGER;
    }
    m_wd.reach(CP_INPUT);

    /* ---- CP 2: modes ---------------------------------------------------- */
    bool event = runModeLogic(cmd, now);
    m_wd.reach(CP_MODE);

    /* ---- CP 3: read-back, safe state, lamp ------------------------------ */
    bool cmds[AB_COUNT] = { m_out.cmd(AB_DRIVER), m_out.cmd(AB_PASSENGER) };
    if (m_rb.check(cmds, mode() == MODE_CRASH, now) & RB_CRITICAL) { /* SWR-06 */
        m_faults.addOwn(FLT_READBACK);
    }
    if (m_faults.firingInhibited()) {                       /* SS-01, SR-18 */
        m_out.allOff();
        m_modes.request(MODE_FAULT, now);
    }
    if (m_faults.passengerLocked()) {                       /* SS-02        */
        m_out.setAirbag(AB_PASSENGER, false);
    }
    bool lamp = (mode() != MODE_ARMED) || m_faults.lampRequest() ||  /* SR-12/13 */
                m_seatInvalidNow;
    m_out.setLamp(lamp);
    if (m_rb.lampFault(lamp)) {
        m_faults.addOwn(FLT_LAMP);
        if (mode() == MODE_STARTUP) {
            m_faults.addOwn(FLT_SELFTEST);   /* lamp test failed (HR-05)  */
        }
    }
    m_wd.reach(CP_OUTPUT);

    /* ---- CP 4: CAN -------------------------------------------------------- */
    runCan(seat, now, event);
    m_wd.reach(CP_CAN);

    /* ---- Watchdog --------------------------------------------------------- */
    m_wd.endCycle(m_hal->nowMs());
    if (m_wd.faulty()) {
        m_faults.addOwn(FLT_FLOW_WDG);
    }
}

/* Channel B only: HS alone for < 100 us, read back, off (HWD 7.6).
 * Expect HS_ONLY: HS closes and LS (channel A) is open. */
/* TPS3430 test: stop the service. WDO must reset the controller within
 * 12.65 ms; the marker tells the next start that the test was running. */
void OutApp::watchdogTest(uint32_t now)
{
    uint32_t t = m_modes.timeInMode(now);
    if ((m_wdTest == WDT_PENDING) && (t >= AFS_WDTEST_AT_MS)) {
        m_hal->writeMarker(AFS_WDTEST_MARK);
        m_wd.setTestPause(true);
        m_wdTest      = WDT_ACTIVE;
        m_wdTestStart = now;
    } else if ((m_wdTest == WDT_ACTIVE) && ((now - m_wdTestStart) > AFS_WDTEST_MAX_MS)) {
        /* Still running: the watchdog did not reset the controller. */
        m_hal->writeMarker(0u);
        m_wd.setTestPause(false);
        m_wdTest = WDT_DONE;
        m_faults.addOwn(FLT_SELFTEST);
    } else {
        /* waiting for the test time or for the reset */
    }
}

/* Supply chain (HR-07): LM4040 reference checks the 3.3 V ADC reference,
 * 5 V and firing supply in range. Runs after the watchdog test. */
void OutApp::supplyTest()
{
    uint16_t ref = m_hal->adcRef();
    uint16_t s5  = m_hal->adcSupply5V();
    uint16_t sf  = m_hal->adcFiringSupply();
    bool ok = (ref >= REF_CODE_MIN) && (ref <= REF_CODE_MAX) &&
              (s5 >= SUP5V_CODE_MIN) && (s5 <= SUP5V_CODE_MAX) &&
              (sf >= FIRE_CODE_MIN) && (sf <= FIRE_CODE_MAX);
    m_supplyTested = true;
    if (!ok) {
        m_faults.addOwn(FLT_SELFTEST);
    }
}

void OutApp::startupTests(uint32_t now)
{
    watchdogTest(now);
    if (m_wdTest != WDT_DONE) {
        return;                              /* nothing else during the test */
    }
    uint32_t t = m_modes.timeInMode(now);
    if (!m_supplyTested && (t >= AFS_SUPPLY_TEST_AT_MS)) {
        supplyTest();
    }
    if (m_ch != CH_B) {
        return;
    }
    for (uint8_t ab = 0u; ab < AB_COUNT; ab++) {
        if (!m_hsTested[ab] && (t >= (AFS_HS_TEST_AT_MS + 10u * ab))) {
            m_out.setAirbag(ab, true);
            m_hal->delayUs(AFS_HS_TEST_US);
            AbState st = m_rb.read(ab);
            m_out.setAirbag(ab, false);
            m_hsTested[ab] = true;
            if (st != AB_HS_ONLY) {
                m_faults.addOwn(FLT_SELFTEST);   /* HS open or LS stuck on */
            }
        }
    }
}

/* SWM-10: SR-11 (self-test before firing), SR-01/02/07 (firing). */
bool OutApp::runModeLogic(uint8_t cmd, uint32_t now)
{
    if (ownFaults() & FLT_MEMORY) {
        m_out.allOff();
        m_modes.forceFault(now);
        return false;
    }
    bool event = false;
    switch (mode()) {
    case MODE_STARTUP:
        m_out.allOff();
        startupTests(now);
        if (m_faults.firingInhibited()) {
            m_modes.request(MODE_FAULT, now);
        } else if ((m_modes.timeInMode(now) >= AFS_STARTUP_MS) &&
                   (m_wdTest == WDT_DONE) && m_supplyTested &&
                   ((m_ch == CH_A) || (m_hsTested[AB_DRIVER] && m_hsTested[AB_PASSENGER]))) {
            m_modes.request(MODE_ARMED, now);
        }
        break;

    case MODE_ARMED:
        if (m_faults.firingInhibited()) {
            m_out.allOff();
            m_modes.request(MODE_FAULT, now);
            break;
        }
        if ((cmd != 0u) && (cmd == m_lastCmd)) {
            if (m_confirmCnt < 0xFFu) { m_confirmCnt++; }
        } else {
            m_confirmCnt = (cmd != 0u) ? 1u : 0u;
        }
        m_lastCmd = cmd;
        if (m_confirmCnt >= AFS_FIRE_CONFIRM_CYCLES) {  /* validated decision */
            m_rb.beginPulse();
            m_out.startPulse(cmd, now);
            m_fired.set(cmd);
            m_modes.request(MODE_CRASH, now);
            event = true;
        }
        break;

    case MODE_CRASH:
        if (m_out.pulseActive() && !m_out.updatePulse(now)) {
            if (m_rb.unconfirmed(m_fired.get()) != 0u) {
                m_faults.addOwn(FLT_FIRE_NOT_CONF);     /* SS-03 */
            }
        }
        break;

    case MODE_FAULT:
    default:
        m_out.allOff();
        break;
    }
    return event;
}

/* SWM-09: SR-14..SR-17 */
void OutApp::runCan(uint8_t seat, uint32_t now, bool event)
{
    uint32_t id;
    uint8_t  data[8];
    uint8_t  len;
    for (uint8_t i = 0u; i < AFS_CAN_RX_MAX_PER_CYCLE; i++) {
        if (!m_hal->canReceive(&id, data, &len)) {
            break;
        }
        m_canRx.onFrame(id, data, len, now);
    }
    m_faults.setCanFault(m_canRx.faulty(now));       /* SR-16: lamp on   */

    /* Crash frame: at the decision, then 2 repeats (SR-14, SR-15). */
    if (event) {
        m_crashLeft   = (uint8_t)(AFS_CAN_CRASH_REPEAT + 1u);
        m_nextCrashMs = now;
    }
    if ((m_crashLeft > 0u) && ((int32_t)(now - m_nextCrashMs) >= 0)) {
        if (!m_faults.crashFrameBlocked()) {          /* SS-04 */
            CrashData c;
            c.channel       = m_ch;
            c.fired         = m_fired.get();
            c.psgSuppressed = m_psgSuppressed ? 1u : 0u;
            c.ownFaults     = ownFaults();
            c.faults6       = role6Faults();
            canPackCrash(c, m_crashAlive, data);
            m_hal->canSend(canIdCrash(m_ch), data, AFS_CAN_TX_DLC);
            m_crashAlive = (uint8_t)((m_crashAlive + 1u) & 0x0Fu);
        }
        m_crashLeft--;
        m_nextCrashMs = now + AFS_CAN_CRASH_REPEAT_MS;
    }

    /* Status frame every 10 ms (SR-17, SWR-09). */
    if ((now - m_lastStatusMs) >= AFS_CAN_STATUS_PERIOD_MS) {
        StatusData s;
        s.channel       = m_ch;
        s.mode          = (uint8_t)mode();
        s.ownFaults     = ownFaults();
        s.faults6       = (uint8_t)(role6Faults() | (m_seatInvalidNow ? F6_SEAT_INVALID : 0u));
        s.seat          = seat;
        s.lamp          = m_out.lampCmd() ? 1u : 0u;
        s.psgSuppressed = m_psgSuppressed ? 1u : 0u;
        s.safeStates    = safeStates();
        canPackStatus(s, m_statusAlive, data);
        m_hal->canSend(canIdStatus(m_ch), data, AFS_CAN_TX_DLC);
        m_statusAlive  = (uint8_t)((m_statusAlive + 1u) & 0x0Fu);
        m_lastStatusMs = now;
    }
}
