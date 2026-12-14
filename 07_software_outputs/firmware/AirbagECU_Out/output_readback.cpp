/* ==========================================================================
 * SWM-07 Output read-back
 * File   : output_readback.cpp
 * ========================================================================== */
#include "output_readback.h"
#include "afs_config.h"

void OutputReadback::init(AfsHal *hal, uint8_t channel)
{
    m_hal       = hal;
    m_ch        = channel;
    m_confirmed = 0u;
    m_hsMissing = 0u;
    m_lampCnt   = 0u;
    for (uint8_t ab = 0u; ab < AB_COUNT; ab++) {
        m_badCnt[ab]     = 0u;
        m_leadActive[ab] = false;
        m_leadStart[ab]  = 0u;
        m_hsMissCnt[ab]  = 0u;
    }
}

AbState OutputReadback::classify(uint16_t hs, uint16_t ls)
{
    bool hsLow  = hs <= RB_LOW_MAX;
    bool hsHigh = hs >= RB_HS_HIGH_MIN;
    bool lsLow  = ls <= RB_LOW_MAX;
    bool lsMid  = (ls >= RB_LS_MID_MIN) && (ls <= RB_LS_MID_MAX);
    if (hsLow && lsLow)  { return AB_OFF; }
    if (hsHigh && lsMid) { return AB_HS_ONLY; }
    if (hsHigh && lsLow) { return AB_FIRED; }
    return AB_INVALID;
}

AbState OutputReadback::read(uint8_t ab)
{
    return classify(m_hal->adcRbHs(ab), m_hal->adcRbLs(ab));
}

uint8_t OutputReadback::check(const bool cmd[AB_COUNT], bool inCrash, uint32_t now)
{
    uint8_t result = 0u;
    for (uint8_t ab = 0u; ab < AB_COUNT; ab++) {
        AbState st = read(ab);
        bool bad   = false;

        if (cmd[ab]) {
            /* Own switch on (firing pulse). Confirm when the airbag fires. */
            if (st == AB_FIRED) {
                m_confirmed |= (uint8_t)(1u << ab);
            }
            /* Channel B sees its own HS on the HS node. */
            if ((m_ch == CH_B) && (st != AB_FIRED) && (st != AB_HS_ONLY)) {
                if (m_hsMissCnt[ab] < 0xFFu) { m_hsMissCnt[ab]++; }
                if (m_hsMissCnt[ab] >= AFS_RB_HS_MISSING) {
                    m_hsMissing |= (uint8_t)(1u << ab);
                }
            } else {
                m_hsMissCnt[ab] = 0u;
            }
            m_badCnt[ab]     = 0u;
            m_leadActive[ab] = false;
            continue;
        }

        /* Own switch off. */
        switch (st) {
        case AB_FIRED:
            /* Airbag fires although own switch is off:
             * own switch stuck on (A: LS, B: HS). Immediate. */
            result |= RB_CRITICAL;
            break;
        case AB_HS_ONLY:
            if (m_ch == CH_B) {
                bad = true;                     /* own HS on without command */
            } else if (!inCrash) {
                /* Channel B is on. It may decide a crash first. If channel A
                 * does not follow within 10 ms, channel B is faulty.      */
                if (!m_leadActive[ab]) {
                    m_leadActive[ab] = true;
                    m_leadStart[ab]  = now;
                } else if ((now - m_leadStart[ab]) > AFS_RB_OTHER_LEAD_MS) {
                    result |= RB_CRITICAL;
                }
            } else {
                /* CRASH: other channel fires an airbag that this channel
                 * does not fire (e.g. passenger). Own switch keeps it off. */
            }
            break;
        case AB_INVALID:
            bad = true;
            break;
        case AB_OFF:
        default:
            m_leadActive[ab] = false;
            break;
        }
        if (bad) {
            if (m_badCnt[ab] < 0xFFu) { m_badCnt[ab]++; }
            if (m_badCnt[ab] >= AFS_RB_DEBOUNCE) {
                result |= RB_CRITICAL;
            }
        } else {
            m_badCnt[ab] = 0u;
        }
    }
    return result;
}

void OutputReadback::beginPulse()
{
    m_confirmed = 0u;
    m_hsMissing = 0u;
    for (uint8_t ab = 0u; ab < AB_COUNT; ab++) {
        m_hsMissCnt[ab] = 0u;
    }
}

uint8_t OutputReadback::unconfirmed(uint8_t mask) const
{
    return (uint8_t)((mask & (uint8_t)~m_confirmed) | (mask & m_hsMissing));
}

/* HR-05: lamp node low = lamp on (either channel). A fault is only seen
 * when this channel commands the lamp on and the node stays high. */
bool OutputReadback::lampFault(bool lampCmdOn)
{
    uint16_t v = m_hal->adcRbLamp();
    bool bad = lampCmdOn ? (v > RB_LAMP_ON_MAX)
                         : ((v > RB_LAMP_ON_MAX) && (v < RB_LAMP_OFF_MIN));
    if (bad) {
        if (m_lampCnt < 0xFFu) { m_lampCnt++; }
    } else {
        m_lampCnt = 0u;
    }
    return m_lampCnt >= AFS_LAMP_DEBOUNCE;
}
