/* ==========================================================================
 * File   : afs_types.h
 * Purpose: Shared types: channels, modes, fault bits, safe states,
 *          interface from Role 6, HAL, protected variables.
 * ========================================================================== */
#ifndef AFS_TYPES_H
#define AFS_TYPES_H

#include <stdint.h>

/* ---- Channel (SWA 7.1): same code on both boards ----------------------- */
#define CH_A   0u     /* Due 1, main,   switches low side  LS1, LS2   */
#define CH_B   1u     /* Due 2, safing, switches high side HS1, HS2   */

/* ---- Airbags ----------------------------------------------------------- */
#define AB_DRIVER      0u
#define AB_PASSENGER   1u
#define AB_COUNT       2u
#define BIT_DRIVER     0x01u
#define BIT_PASSENGER  0x02u
#define BIT_BOTH       0x03u

/* ---- Operating modes (SRS 7.4, SWA 7.5) -------------------------------- */
enum AfsMode {
    MODE_STARTUP = 0,   /* self-test, firing blocked, lamp on            */
    MODE_ARMED   = 1,   /* driving, firing allowed                       */
    MODE_CRASH   = 2,   /* firing done/active, stays until power cycle   */
    MODE_FAULT   = 3    /* SS-01, latched until power cycle              */
};

/* ---- Own fault bits (SWM-06..10 -> SWM-11) ----------------------------- */
#define FLT_READBACK      0x01u  /* output read-back differs       -> SS-01 */
#define FLT_FLOW_WDG      0x02u  /* program flow / cycle time      -> SS-01 */
#define FLT_INPUT_INTEG   0x04u  /* firing command corrupted       -> SS-01 */
#define FLT_MEMORY        0x08u  /* protected variable corrupted   -> SS-01 */
#define FLT_CAN_RX        0x10u  /* main ECU message bad/missing   -> SS-04 */
#define FLT_LAMP          0x20u  /* lamp read-back                 -> SS-03 */
#define FLT_SELFTEST      0x40u  /* power-on self-test failed      -> SS-01 */
#define FLT_FIRE_NOT_CONF 0x80u  /* firing not confirmed           -> SS-03 */

/* ---- Fault flags from Role 6 (SWI-07) ---------------------------------- */
#define F6_SENSOR_RANGE   0x01u  /* SWM-01 range fault        -> SS-03, SS-04 */
#define F6_PLAUSIBILITY   0x02u  /* SWM-02 sensors disagree   -> SS-01, SS-04 */
#define F6_SEAT_INVALID   0x04u  /* SWM-04 seat input invalid -> SS-02        */
#define F6_MEMORY         0x08u  /* SWM-05 memory check       -> SS-01        */
#define F6_CROSSLINK      0x10u  /* SWM-12 cross link lost    -> SS-03, SS-04 */
#define F6_ALL            0x1Fu

/* ---- Safe states (SCD 7.1) --------------------------------------------- */
#define SS_01  0x01u   /* firing inhibited                     */
#define SS_02  0x02u   /* passenger airbag suppressed          */
#define SS_03  0x04u   /* degraded, driver warned              */
#define SS_04  0x08u   /* crash frame blocked, fault reported  */

/* ---- Baby-seat state (SWI-03, from SWM-04) ----------------------------- */
#define SEAT_NONE     0u
#define SEAT_BABY     1u
#define SEAT_INVALID  2u

/* ---- Interface from Role 6, once per cycle (SWI-04, SWI-03, SWI-07) ---- */
struct Role6Output {
    uint8_t fireCmd;      /* SWI-04: bit0 driver, bit1 passenger            */
    uint8_t fireCmdInv;   /* must be (uint8_t)~fireCmd                      */
    uint8_t seatState;    /* SWI-03: SEAT_NONE / SEAT_BABY / SEAT_INVALID   */
    uint8_t faults6;      /* SWI-07: F6_xxx                                 */
};

/* ---- Protected 8-bit value: value + inverted copy (SWR-13) ------------- */
struct SafeU8 {
    uint8_t val;
    uint8_t inv;
    void    set(uint8_t x)  { val = x; inv = (uint8_t)~x; }
    uint8_t get() const     { return val; }
    bool    ok() const      { return (uint8_t)(val ^ inv) == 0xFFu; }
};

/* ---- Hardware abstraction layer ----------------------------------------
 * Arduino Due: AirbagECU_Out.ino     PC tests: tests/fake_hal.h          */
/* Reset cause after start (SAM3X RSTC_SR.RSTTYP) */
#define RST_POWER_ON   0u   /* general / backup reset                     */
#define RST_EXTERNAL   1u   /* NRST pin low: TPS3430 WDO or TPS3809       */
#define RST_INT_WDT    2u   /* SAM3X internal watchdog                    */
#define RST_SOFTWARE   3u   /* software reset (e.g. after upload)         */

class AfsHal {
public:
    virtual ~AfsHal() {}
    virtual uint32_t nowMs() = 0;
    virtual void     delayUs(uint16_t us) = 0;
    virtual void     setSwitch(uint8_t airbag, bool on) = 0; /* own switch  */
    virtual void     setLamp(bool on) = 0;
    virtual void     pulseWdi() = 0;                         /* TPS3430     */
    virtual void     kickInternalWdt() = 0;
    virtual uint16_t adcRbHs(uint8_t airbag) = 0;            /* 0..4095     */
    virtual uint16_t adcRbLs(uint8_t airbag) = 0;
    virtual uint16_t adcRbLamp() = 0;
    virtual bool     canSend(uint32_t id, const uint8_t *data, uint8_t len) = 0;
    virtual bool     canReceive(uint32_t *id, uint8_t *data, uint8_t *len) = 0;
    virtual uint8_t  resetCause() = 0;                       /* RST_xxx     */
    virtual uint32_t readMarker() = 0;                       /* backup reg. */
    virtual void     writeMarker(uint32_t v) = 0;
    virtual uint16_t adcRef() = 0;                           /* LM4040      */
    virtual uint16_t adcSupply5V() = 0;
    virtual uint16_t adcFiringSupply() = 0;
};

#endif
