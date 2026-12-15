/* ==========================================================================
 * SWM-07 Output read-back
 * File   : output_readback.h
 * Purpose: Read HS and LS node of each airbag and the lamp node (ADC,
 *          HWD 7.6), classify, compare with the command (SWI-05) and
 *          report to the fault manager (SWI-06).
 * Trace  : SR-10, SR-11 / SWR-06, SWR-07
 *
 * Airbag node states (both channels read both nodes):
 *   OFF      HS low,  LS low    (also "LS only": not visible, see SWD 9)
 *   HS_ONLY  HS high, LS mid    (high side on, low side off)
 *   FIRED    HS high, LS low    (both switches on)
 *   INVALID  any other combination or a value between the bands
 * ========================================================================== */
#ifndef OUTPUT_READBACK_H
#define OUTPUT_READBACK_H

#include "afs_types.h"

enum AbState { AB_OFF = 0, AB_HS_ONLY = 1, AB_FIRED = 2, AB_INVALID = 3 };

#define RB_CRITICAL   0x01u   /* -> FLT_READBACK (SS-01)          */

class OutputReadback {
public:
    void    init(AfsHal *hal, uint8_t channel);
    static AbState classify(uint16_t hs, uint16_t ls);
    AbState read(uint8_t ab);
    /* Check both airbags. cmd = own command, inCrash = CRASH mode. */
    uint8_t check(const bool cmd[AB_COUNT], bool inCrash, uint32_t now);
    void    beginPulse();
    uint8_t unconfirmed(uint8_t mask) const;   /* airbags never seen FIRED */
    bool    lampFault(bool lampCmdOn);

private:
    AfsHal  *m_hal;
    uint8_t  m_ch;
    uint8_t  m_badCnt[AB_COUNT];
    bool     m_leadActive[AB_COUNT];
    uint32_t m_leadStart[AB_COUNT];
    uint8_t  m_hsMissCnt[AB_COUNT];
    uint8_t  m_confirmed;
    uint8_t  m_hsMissing;
    uint8_t  m_lampCnt;
};

#endif
