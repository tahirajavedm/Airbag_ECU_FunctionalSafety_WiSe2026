/* ==========================================================================
 * SWM-08 Watchdog handler
 * File   : watchdog_handler.h
 * Purpose: Program flow monitoring with checkpoints (SWI-12). The TPS3430
 *          window watchdog is serviced every 5th cycle (5 ms), only when
 *          all 5 cycles passed all checkpoints in order and on time.
 *          A bad cycle latches a flow fault: no more service -> the
 *          watchdog resets the controller within 12.65 ms (HWD 7.8).
 * Trace  : SR-19 / SWR-08
 * ========================================================================== */
#ifndef WATCHDOG_HANDLER_H
#define WATCHDOG_HANDLER_H

#include "afs_types.h"

#define CP_INPUT   1u   /* Role 6 output read and checked  */
#define CP_MODE    2u   /* mode logic done                 */
#define CP_OUTPUT  3u   /* outputs, read-back, lamp done   */
#define CP_CAN     4u   /* CAN done                        */
#define CP_LAST    CP_CAN

class WatchdogHandler {
public:
    void init(AfsHal *hal, uint32_t now);
    void beginCycle(uint32_t now);
    void reach(uint8_t checkpoint);
    bool endCycle(uint32_t now);           /* true = watchdog serviced */
    bool faulty() const { return m_fault; }
    /* Power-on watchdog test: stop serving the external watchdog on
     * purpose. The internal WDT is still served. */
    void setTestPause(bool p) { m_pause = p; }

private:
    AfsHal  *m_hal;
    uint8_t  m_next;
    bool     m_seqError;
    uint32_t m_cycleStart;
    uint32_t m_prevStart;
    uint8_t  m_cycles;
    uint32_t m_lastService;
    bool     m_fault;
    bool     m_pause;
};

#endif
