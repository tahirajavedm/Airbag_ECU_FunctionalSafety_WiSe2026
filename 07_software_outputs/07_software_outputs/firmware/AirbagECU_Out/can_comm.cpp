/* ==========================================================================
 * SWM-09 CAN communication
 * File   : can_comm.cpp
 * ========================================================================== */
#include "can_comm.h"
#include "afs_config.h"

/* CRC-8 SAE J1850: poly 0x1D, init 0xFF, final XOR 0xFF (DM-07).
 * Check value "123456789" = 0x4B (MT-07-19). */
uint8_t afsCrc8(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0xFFu;
    for (uint8_t i = 0u; i < len; i++) {
        crc ^= data[i];
        for (uint8_t b = 0u; b < 8u; b++) {
            crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ 0x1Du) : (uint8_t)(crc << 1);
        }
    }
    return (uint8_t)(crc ^ 0xFFu);
}

uint32_t canIdCrash(uint8_t channel)
{
    return (channel == CH_B) ? AFS_CAN_ID_CRASH_B : AFS_CAN_ID_CRASH_A;
}

uint32_t canIdStatus(uint8_t channel)
{
    return (channel == CH_B) ? AFS_CAN_ID_STATUS_B : AFS_CAN_ID_STATUS_A;
}

void canPackStatus(const StatusData &s, uint8_t alive, uint8_t out[8])
{
    out[0] = (uint8_t)((s.mode & 0x0Fu) | ((s.channel & 1u) << 7));
    out[1] = s.ownFaults;
    out[2] = s.faults6;
    out[3] = (uint8_t)((s.seat & 0x03u) | ((s.lamp & 1u) << 4) | ((s.psgSuppressed & 1u) << 5));
    out[4] = (uint8_t)(s.safeStates & 0x0Fu);
    out[5] = AFS_SW_VERSION;
    out[6] = (uint8_t)(alive & 0x0Fu);
    out[7] = afsCrc8(out, 7u);
}

void canPackCrash(const CrashData &c, uint8_t alive, uint8_t out[8])
{
    out[0] = (uint8_t)((c.fired & BIT_BOTH) | ((c.psgSuppressed & 1u) << 2) |
                       ((c.channel & 1u) << 7));
    out[1] = c.ownFaults;
    out[2] = c.faults6;
    out[3] = 0u;
    out[4] = 0u;
    out[5] = 0u;
    out[6] = (uint8_t)(alive & 0x0Fu);
    out[7] = afsCrc8(out, 7u);
}

bool canCheckFrame8(const uint8_t in[8])
{
    return afsCrc8(in, 7u) == in[7];
}

bool a05CrashEvent(const uint8_t frameA[8], uint32_t tA,
                   const uint8_t frameB[8], uint32_t tB)
{
    if (!canCheckFrame8(frameA) || !canCheckFrame8(frameB)) {
        return false;
    }
    if (((frameA[0] & 0x80u) != 0u) || ((frameB[0] & 0x80u) == 0u)) {
        return false;                         /* channel bit must match ID */
    }
    if (((frameA[0] & BIT_BOTH) == 0u) || ((frameB[0] & BIT_BOTH) == 0u)) {
        return false;                         /* both must report firing   */
    }
    uint32_t dt = (tA >= tB) ? (tA - tB) : (tB - tA);
    return dt <= AFS_A05_WINDOW_MS;
}

void CanRxMonitor::init(uint32_t now)
{
    m_lastValidMs = now;          /* start-up grace = one timeout */
    m_lastAlive   = 0u;
    m_haveAlive   = false;
    m_badCnt      = 0u;
}

/* SWR-10: reject wrong ID, length, CRC or alive counter. */
bool CanRxMonitor::onFrame(uint32_t id, const uint8_t *data, uint8_t len, uint32_t now)
{
    if (id != AFS_CAN_ID_MAIN_ECU) {
        return false;             /* other traffic (e.g. other channel): ignore */
    }
    bool valid = (len == AFS_CAN_RX_DLC) && (afsCrc8(data, 1u) == data[1]) &&
                 (data[0] <= 0x0Fu);
    if (valid) {
        uint8_t alive = data[0];
        if (m_haveAlive && (alive != (uint8_t)((m_lastAlive + 1u) & 0x0Fu))) {
            valid = false;        /* repeated or lost message */
        }
        m_lastAlive = alive;      /* re-sync on the next message */
        m_haveAlive = true;
    }
    if (valid) {
        m_badCnt      = 0u;
        m_lastValidMs = now;
    } else if (m_badCnt < 0xFFu) {
        m_badCnt++;
    }
    return valid;
}

bool CanRxMonitor::faulty(uint32_t now) const
{
    return ((now - m_lastValidMs) > AFS_CAN_RX_TIMEOUT_MS) ||
           (m_badCnt >= AFS_CAN_RX_BAD_LIMIT);
}
