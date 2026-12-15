/* ==========================================================================
 * SWM-09 CAN communication
 * File   : can_comm.h
 * Purpose: Crash frame, status frame, main ECU message check.
 * Trace  : SR-14, SR-15, SR-16, SR-17 / SWR-09, SWR-10, SWR-16
 *
 * TX crash frame   0x050 (A) / 0x051 (B), DLC 8, at the firing decision,
 *                  repeated 2x every 10 ms. Blocked while a crash-detection
 *                  fault is active (SS-04).
 *   B0 bit0 driver fired, bit1 passenger fired, bit2 passenger suppressed,
 *      bit7 channel (0 = A, 1 = B)
 *   B1 own fault bits (FLT_xxx)   B2 Role 6 fault flags (F6_xxx)
 *   B3..B5 0   B6 alive counter 0..15   B7 CRC-8 SAE J1850 over B0..B6
 *
 * TX status frame  0x052 (A) / 0x053 (B), DLC 8, every 10 ms
 *   B0 bit0..3 mode, bit7 channel   B1 own fault bits   B2 Role 6 flags
 *   B3 bit0..1 seat state, bit4 lamp on, bit5 passenger suppressed
 *   B4 active safe states (bit0 SS-01 .. bit3 SS-04)
 *   B5 software version   B6 alive counter   B7 CRC-8
 *
 * RX main ECU      0x100, DLC 2, every 100 ms
 *   B0 alive counter 0..15 (+1 each frame)   B1 CRC-8 over B0
 *   Missing 300 ms or 3 invalid in a row = CAN fault (SS-04, lamp on).
 * ========================================================================== */
#ifndef CAN_COMM_H
#define CAN_COMM_H

#include "afs_types.h"

struct StatusData {
    uint8_t channel, mode, ownFaults, faults6, seat, lamp, psgSuppressed, safeStates;
};
struct CrashData {
    uint8_t channel, fired, psgSuppressed, ownFaults, faults6;
};

uint8_t afsCrc8(const uint8_t *data, uint8_t len);
void    canPackStatus(const StatusData &s, uint8_t alive, uint8_t out[8]);
void    canPackCrash(const CrashData &c, uint8_t alive, uint8_t out[8]);
bool    canCheckFrame8(const uint8_t in[8]);                /* CRC check */
uint32_t canIdCrash(uint8_t channel);
uint32_t canIdStatus(uint8_t channel);

/* A-05 (main ECU rule, HWD 7.16): a crash event is valid only if crash
 * frames of channel A (0x050) and B (0x051) are both valid (CRC, channel
 * bit), both report a fired airbag and arrive within 20 ms of each other.
 * The alive counter is checked by the receiver per ID (DM-07).
 * Used by the PC main ECU of role 8 and by the module tests.            */
bool    a05CrashEvent(const uint8_t frameA[8], uint32_t tA,
                      const uint8_t frameB[8], uint32_t tB);

class CanRxMonitor {
public:
    void init(uint32_t now);
    bool onFrame(uint32_t id, const uint8_t *data, uint8_t len, uint32_t now);
    bool faulty(uint32_t now) const;
private:
    uint32_t m_lastValidMs;
    uint8_t  m_lastAlive;
    bool     m_haveAlive;
    uint8_t  m_badCnt;
};

#endif
