/* ==========================================================================
 * Role 7 cyclic part (SWA 7.2 steps 4 to 7)
 * File   : out_app.h
 * Purpose: Runs SWM-06..SWM-11 once per 1 ms cycle with the output of
 *          Role 6 (SWI-03, SWI-04, SWI-07).
 * ========================================================================== */
#ifndef OUT_APP_H
#define OUT_APP_H

#include "afs_types.h"
#include "mode_manager.h"
#include "fault_manager.h"
#include "output_driver.h"
#include "output_readback.h"
#include "watchdog_handler.h"
#include "can_comm.h"

#define WDT_PENDING  0u
#define WDT_ACTIVE   1u
#define WDT_DONE     2u

class OutApp {
public:
    void    init(AfsHal *hal, uint8_t channel);
    void    step(const Role6Output &in);

    AfsMode mode() const          { return m_modes.mode(); }
    uint8_t ownFaults() const     { return m_faults.own(); }
    uint8_t role6Faults() const   { return m_faults.role6(); }
    /* SS-02 is active at once while the seat input is invalid (SR-18);
     * it is latched until power cycle only after AFS_SEAT_LATCH_MS (F-02). */
    uint8_t safeStates() const    {
        return (uint8_t)(m_faults.safeStates() | (m_seatInvalidNow ? SS_02 : 0u));
    }
    bool    lampOn() const        { return m_out.lampCmd(); }
    uint8_t firedMask() const     { return m_fired.get(); }
    uint8_t channel() const       { return m_ch; }
    uint8_t wdTestState() const   { return m_wdTest; }
    ModeManager     &modes()      { return m_modes; }      /* test hooks */
    FaultManager    &faults()     { return m_faults; }
    WatchdogHandler &watchdog()   { return m_wd; }
    void    testCorruptFired()    { m_fired.inv ^= 0x01u; }

private:
    bool    runModeLogic(uint8_t cmd, uint32_t now);
    void    startupTests(uint32_t now);
    void    watchdogTest(uint32_t now);
    void    supplyTest();
    void    runCan(uint8_t seat, uint32_t now, bool event);

    AfsHal         *m_hal;
    uint8_t         m_ch;
    ModeManager     m_modes;
    FaultManager    m_faults;
    OutputDriver    m_out;
    OutputReadback  m_rb;
    WatchdogHandler m_wd;
    CanRxMonitor    m_canRx;
    SafeU8          m_fired;
    uint8_t         m_inputBadCnt;
    uint8_t         m_lastCmd;
    uint8_t         m_confirmCnt;
    bool            m_psgSuppressed;
    bool            m_seatInvalidNow;      /* live, not latched (F-02) */
    uint32_t        m_seatInvalidSince;
    bool            m_hsTested[AB_COUNT];
    uint8_t         m_wdTest;          /* WDT_PENDING / WDT_ACTIVE / WDT_DONE */
    uint32_t        m_wdTestStart;
    bool            m_supplyTested;
    uint8_t         m_statusAlive;
    uint8_t         m_crashAlive;
    uint32_t        m_lastStatusMs;
    uint8_t         m_crashLeft;
    uint32_t        m_nextCrashMs;
};

#endif
