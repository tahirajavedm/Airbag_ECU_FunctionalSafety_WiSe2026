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
        ss |= SS_03;
    }
    if ((o & FLT_CAN_RX) || crashFrameBlocked()) {
        ss |= SS_04;
    }
    return ss;
}

/* SR-15, SWR-16: no crash frame while a crash-detection fault is active. */
bool FaultManager::crashFrameBlocked() const
{
    return (role6() & (F6_SENSOR_RANGE | F6_PLAUSIBILITY | F6_CROSSLINK)) != 0u;
}
