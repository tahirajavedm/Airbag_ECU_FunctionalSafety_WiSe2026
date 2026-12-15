/* ==========================================================================
 * SWM-06 Output driver
 * File   : output_driver.cpp
 * ========================================================================== */
#include "output_driver.h"
#include "afs_config.h"

void OutputDriver::init(AfsHal *hal)
{
    m_hal        = hal;
    m_pulse      = false;
    m_pulseStart = 0u;
    allOff();
    setLamp(true);                       /* lamp on at start (SWR-07)   */
}

/* SS-01: own switches off. Pins also have pull-downs (HWD 7.6). */
void OutputDriver::allOff()
{
    for (uint8_t ab = 0u; ab < AB_COUNT; ab++) {
        setAirbag(ab, false);
    }
    m_pulse = false;
}

void OutputDriver::setAirbag(uint8_t ab, bool on)
{
    m_cmd[ab] = on;
    m_hal->setSwitch(ab, on);
}

/* SWR-04: switch on the own switch of each airbag in mask. */
void OutputDriver::startPulse(uint8_t mask, uint32_t now)
{
    mask &= BIT_BOTH;
    if (mask == 0u) {
        return;
    }
    for (uint8_t ab = 0u; ab < AB_COUNT; ab++) {
        if (mask & (uint8_t)(1u << ab)) {
            setAirbag(ab, true);
        }
    }
    m_pulse      = true;
    m_pulseStart = now;
}

bool OutputDriver::updatePulse(uint32_t now)
{
    if (!m_pulse) {
        return false;
    }
    if ((now - m_pulseStart) >= AFS_FIRE_PULSE_MS) {
        allOff();
        return false;
    }
    return true;
}

void OutputDriver::setLamp(bool on)
{
    m_lamp = on;
    m_hal->setLamp(on);
}
