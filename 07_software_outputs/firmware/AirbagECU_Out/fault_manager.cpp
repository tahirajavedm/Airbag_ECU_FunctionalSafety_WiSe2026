/* ==========================================================================
 * SWM-11 Fault manager
 * File   : fault_manager.cpp
 * ========================================================================== */
#include "fault_manager.h"

void FaultManager::init()
{
    m_own.set(0u);
    m_f6.set(0u);
    m_can = false;
}

void FaultManager::addOwn(uint8_t bits)
{
    m_own.set((uint8_t)(m_own.get() | (bits & (uint8_t)~FLT_CAN_RX)));
}

/* Latched Role 6 faults. F6_SEAT_INVALID is latched by the app only after
 * AFS_SEAT_LATCH_MS (F-02), so the app passes it here only then. */
void FaultManager::addRole6(uint8_t f6)
{
    m_f6.set((uint8_t)(m_f6.get() | (f6 & F6_ALL)));
}

void FaultManager::setCanFault(bool active)
{
    m_can = active;
}

/* Mapping of SCD 7.6 (fault reaction table). */
uint8_t FaultManager::safeStates() const
{
    uint8_t o  = own();
    uint8_t f6 = role6();
    uint8_t ss = 0u;
    if ((o & (FLT_READBACK | FLT_FLOW_WDG | FLT_INPUT_INTEG | FLT_MEMORY | FLT_SELFTEST)) ||
        (f6 & (F6_PLAUSIBILITY | F6_MEMORY))) {
        ss |= SS_01;
    }
    if (f6 & F6_SEAT_INVALID) {
        ss |= SS_02;
    }
    if ((o & (FLT_LAMP | FLT_FIRE_NOT_CONF)) || (f6 & (F6_SENSOR_RANGE | F6_CROSSLINK))) {
        ss |= SS_03;                /* degraded: lamp, airbags stay armed */
    }
    if ((o & FLT_CAN_RX) || crashFrameBlocked()) {
        ss |= SS_04;
    }
    return ss;
}

/* SR-15, SWR-16: no crash frame while a crash-detection fault is active.
 * Finding F-04 (decision roles 3, 7): "crash-detection fault" = the crash
 * decision itself is not valid = plausibility fault (SS-01, firing is
 * inhibited too). After a range fault or a cross-link loss the airbags
 * still fire on valid channels, so the crash frame is sent (SG-04).
 * SG-05 stays protected: main ECU acts only if both boards agree (A-08). */
bool FaultManager::crashFrameBlocked() const
{
    return (role6() & F6_PLAUSIBILITY) != 0u;
}
