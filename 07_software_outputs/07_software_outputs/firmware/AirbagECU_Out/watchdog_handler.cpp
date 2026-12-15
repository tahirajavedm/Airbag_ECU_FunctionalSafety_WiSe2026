/* ==========================================================================
 * SWM-08 Watchdog handler
 * File   : watchdog_handler.cpp
 * ========================================================================== */
#include "watchdog_handler.h"
#include "afs_config.h"

void WatchdogHandler::init(AfsHal *hal, uint32_t now)
{
    m_hal         = hal;
    m_next        = CP_INPUT;
    m_seqError    = false;
    m_cycleStart  = now;
    m_prevStart   = now;
    m_cycles      = 0u;
    m_lastService = now;
    m_fault       = false;
    m_pause       = false;
}

void WatchdogHandler::beginCycle(uint32_t now)
{
    m_prevStart  = m_cycleStart;
    m_cycleStart = now;
    m_next       = CP_INPUT;
    m_seqError   = false;
}

void WatchdogHandler::reach(uint8_t checkpoint)
{
    if (checkpoint == m_next) {
        m_next++;
    } else {
        m_seqError = true;
    }
}

bool WatchdogHandler::endCycle(uint32_t now)
{
    bool complete = (!m_seqError) && (m_next == (uint8_t)(CP_LAST + 1u));
    bool onTime   = (now - m_prevStart) <= AFS_CYCLE_MAX_MS;
    if (!complete || !onTime) {
        m_fault = true;                         /* latched */
    }
    if (m_fault) {
        return false;                           /* never serviced again */
    }
    m_cycles++;
    if ((m_cycles >= AFS_WD_SERVICE_CYCLES) &&
        ((now - m_lastService) >= AFS_WD_MIN_GAP_MS)) {
        if (!m_pause) {
            m_hal->pulseWdi();                  /* external TPS3430 */
        }
        m_hal->kickInternalWdt();               /* second layer     */
        m_lastService = now;
        m_cycles      = 0u;
        return true;
    }
    return false;
}
