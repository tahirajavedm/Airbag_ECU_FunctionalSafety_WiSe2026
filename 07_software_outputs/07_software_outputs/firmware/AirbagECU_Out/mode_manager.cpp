/* ==========================================================================
 * SWM-10 Mode manager
 * File   : mode_manager.cpp
 * ========================================================================== */
#include "mode_manager.h"

void ModeManager::init(uint32_t now)
{
    set(MODE_STARTUP, now);
}

void ModeManager::set(AfsMode m, uint32_t now)
{
    m_mode.set((uint8_t)m);
    m_entryMs = now;
    m_entry.set((uint8_t)(now & 0xFFu));
}

/* SWA 7.5. FAULT is latched until power cycle. CRASH stays until power
 * cycle, except a fault (SG-01 wins, SRS 7.8). */
bool ModeManager::allowed(AfsMode from, AfsMode to)
{
    switch (from) {
    case MODE_STARTUP: return (to == MODE_ARMED) || (to == MODE_FAULT);
    case MODE_ARMED:   return (to == MODE_CRASH) || (to == MODE_FAULT);
    case MODE_CRASH:   return (to == MODE_FAULT);
    case MODE_FAULT:   return false;
    default:           return false;
    }
}

bool ModeManager::request(AfsMode target, uint32_t now)
{
    if (!allowed(mode(), target)) {
        return false;
    }
    set(target, now);
    return true;
}

/* SWR-13: a corrupt mode value cannot use the table. Write a valid FAULT. */
void ModeManager::forceFault(uint32_t now)
{
    set(MODE_FAULT, now);
}
