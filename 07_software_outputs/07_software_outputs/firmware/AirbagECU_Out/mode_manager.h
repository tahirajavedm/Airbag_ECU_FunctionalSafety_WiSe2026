/* ==========================================================================
 * SWM-10 Mode manager
 * File   : mode_manager.h
 * Purpose: Operating modes (SWA 7.5) with a fixed transition table.
 *          Mode stored redundantly (SWR-13).
 * Trace  : SR-11, SR-18 / SWR-07, SWR-11, SWR-13
 * ========================================================================== */
#ifndef MODE_MANAGER_H
#define MODE_MANAGER_H

#include "afs_types.h"

class ModeManager {
public:
    void     init(uint32_t now);
    AfsMode  mode() const { return (AfsMode)m_mode.get(); }
    bool     request(AfsMode target, uint32_t now);    /* false = not allowed */
    void     forceFault(uint32_t now);                  /* memory fault only   */
    uint32_t timeInMode(uint32_t now) const { return now - m_entryMs; }
    bool     integrityOk() const {
        return m_mode.ok() && m_entry.ok() &&
               ((uint8_t)(m_entryMs & 0xFFu) == m_entry.get());
    }
    static bool allowed(AfsMode from, AfsMode to);
    void     testCorrupt() { m_mode.val ^= 0x01u; }     /* test hooks (MT-07-26, 49) */
    void     testCorruptEntry(bool copy) { if (copy) { m_entry.inv ^= 0x01u; } else { m_entryMs ^= 0x01u; } }

private:
    void     set(AfsMode m, uint32_t now);
    SafeU8   m_mode;
    SafeU8   m_entry;
    uint32_t m_entryMs;
};

#endif
