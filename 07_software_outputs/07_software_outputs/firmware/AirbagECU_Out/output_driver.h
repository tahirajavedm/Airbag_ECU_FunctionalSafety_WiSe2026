/* ==========================================================================
 * SWM-06 Output driver
 * File   : output_driver.h
 * Purpose: Own airbag switches (channel A: LS1/LS2, channel B: HS1/HS2),
 *          firing pulse, warning lamp. An airbag fires only if both
 *          channels switch on (2oo2, HWD 7.2).
 * Trace  : SR-01, SR-02, SR-04, SR-07, SR-12, SR-13 / SWR-04, SWR-05, SWR-11
 * ========================================================================== */
#ifndef OUTPUT_DRIVER_H
#define OUTPUT_DRIVER_H

#include "afs_types.h"

class OutputDriver {
public:
    void    init(AfsHal *hal);
    void    allOff();
    void    setAirbag(uint8_t ab, bool on);
    void    startPulse(uint8_t mask, uint32_t now);
    bool    updatePulse(uint32_t now);              /* true while pulse runs */
    bool    pulseActive() const { return m_pulse; }
    bool    cmd(uint8_t ab) const { return m_cmd[ab]; }
    void    setLamp(bool on);
    bool    lampCmd() const { return m_lamp; }

private:
    AfsHal  *m_hal;
    bool     m_cmd[AB_COUNT];
    bool     m_lamp;
    bool     m_pulse;
    uint32_t m_pulseStart;
};

#endif
