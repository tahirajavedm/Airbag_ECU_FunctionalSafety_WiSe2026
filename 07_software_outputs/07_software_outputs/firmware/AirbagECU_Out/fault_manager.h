/* ==========================================================================
 * SWM-11 Fault manager
 * File   : fault_manager.h
 * Purpose: Collect faults (own + Role 6, SWI-06/07), map them to the safe
 *          states SS-01..SS-04 (SCD 7.1, 7.6), request the warning lamp.
 *          Faults are latched until power cycle; CAN fault is live.
 * Trace  : SR-12, SR-13, SR-15, SR-16, SR-18 / SWR-11
 * ========================================================================== */
#ifndef FAULT_MANAGER_H
#define FAULT_MANAGER_H

#include "afs_types.h"

class FaultManager {
public:
    void    init();
    void    addOwn(uint8_t bits);
    void    addRole6(uint8_t f6);
    void    setCanFault(bool active);
    uint8_t own() const     { return (uint8_t)(m_own.get() | (m_can ? FLT_CAN_RX : 0u)); }
    uint8_t role6() const   { return m_f6.get(); }
    uint8_t safeStates() const;
    bool    firingInhibited() const   { return (safeStates() & SS_01) != 0u; }
    bool    passengerLocked() const   { return (safeStates() & SS_02) != 0u; }
    bool    crashFrameBlocked() const;
    bool    lampRequest() const       { return (own() | role6()) != 0u; }
    bool    integrityOk() const       { return m_own.ok() && m_f6.ok(); }
    void    testCorrupt()             { m_f6.inv ^= 0x10u; }   /* test hooks */
    void    testCorruptOwn()          { m_own.inv ^= 0x01u; }

private:
    SafeU8 m_own;
    SafeU8 m_f6;
    bool   m_can;
};

#endif
