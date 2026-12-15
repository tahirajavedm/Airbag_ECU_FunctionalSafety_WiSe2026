/* ==========================================================================
 * Airbag ECU - Role 7 (SWD-OUT): outputs, CAN and operating modes
 * File   : afs_config.h
 * Purpose: All fixed values in one place.
 * Sources: SRS v0.5 7.5/7.7, SWA v0.5 7.2, SCD v0.6, HWD v0.7 7.6-7.9
 * ========================================================================== */
#ifndef AFS_CONFIG_H
#define AFS_CONFIG_H

#include <stdint.h>

#define AFS_SW_VERSION            0x05u

/* ---- Timing (SRS 7.7, SWR-01) ------------------------------------------ */
#define AFS_CYCLE_MS              1u      /* cyclic loop, SWR-01                 */
#define AFS_CYCLE_MAX_MS          3u      /* longer cycle = program flow fault   */
#define AFS_STARTUP_MS            2500u   /* after the WD test reset. Power-on to
                                          * armed: 200 + 10 + 12.65 + 230 + 2500
                                          * = 2.95 s <= 3 s (SRS 7.7)           */
#define AFS_LAMP_DEBOUNCE         3u      /* cycles, lamp read-back              */

/* ---- Power-on output test, channel B only (HWD 7.6, SWR-07) ----------- */
#define AFS_HS_TEST_AT_MS         20u     /* driver HS test; passenger +10 ms    */
#define AFS_HS_TEST_US            50u     /* HS alone, < 100 us (HWD 7.6)        */

/* ---- Watchdog test at power-on (SR-11 v0.5, SWR-07, DM-05) -------------
 * Cold start: stop serving the TPS3430 on purpose. Its WDO must reset the
 * controller within 12.65 ms. A marker in a backup register survives the
 * reset. Next start: marker + external reset = test passed.              */
#define AFS_WDTEST_AT_MS          10u     /* start of the test in STARTUP        */
#define AFS_WDTEST_MAX_MS         20u     /* no reset after 20 ms = TPS3430 fail */
#define AFS_WDTEST_MARK           0x57445445uL  /* "WDTE"                        */

/* ---- Supply test at power-on (SR-11 v0.5, HR-07, HWD 7.7/7.8) ----------
 * ADC codes, 12 bit, reference = 3.3 V supply.
 * LM4040 2.048 V: code 2541 at 3.30 V. Window 2400..2700 = 3.11..3.49 V.
 * 5 V and firing supply via 10k/10k: 5.0 V = code 3102.                 */
#define AFS_SUPPLY_TEST_AT_MS     40u
#define REF_CODE_MIN              2400u
#define REF_CODE_MAX              2700u
#define SUP5V_CODE_MIN            2792u   /* 4.5 V */
#define SUP5V_CODE_MAX            3413u   /* 5.5 V */
#define FIRE_CODE_MIN             2482u   /* 4.0 V (diode drop, reserve)  */
#define FIRE_CODE_MAX             3413u   /* 5.5 V */

/* ---- Firing (SR-07, SWR-04) -------------------------------------------- */
#define AFS_FIRE_CONFIRM_CYCLES   2u      /* same command in 2 cycles            */
#ifndef AFS_LAB_DEMO
#define AFS_LAB_DEMO              1       /* 1 = test board with LEDs            */
#endif
#if AFS_LAB_DEMO
#define AFS_FIRE_PULSE_MS         1000u   /* LED visible in the demo             */
#else
#define AFS_FIRE_PULSE_MS         5u      /* squib current pulse (target)        */
#endif

/* ---- Output read-back, ADC codes 0..4095 (HWD 7.6, SWR-06) ------------ */
#define RB_LOW_MAX                600u    /* node "low"   (0 .. 0.2 V)           */
#define RB_HS_HIGH_MIN            2200u   /* HS node on   (nominal 2700)         */
#define RB_LS_MID_MIN             1200u   /* LS node, HS on and LS off           */
#define RB_LS_MID_MAX             2100u   /*              (nominal 1650)         */
#define RB_LAMP_ON_MAX            600u    /* lamp on  (nominal 0.2 V)            */
#define RB_LAMP_OFF_MIN           1500u   /* lamp off (nominal 2050)             */
#define AFS_RB_DEBOUNCE           2u      /* cycles; > 100 us HS test of chan. B */
#define AFS_RB_OTHER_LEAD_MS      10u     /* chan. A: other channel may fire     */
                                          /* first; = firing deadline SR-07      */
#define AFS_RB_HS_MISSING         3u      /* chan. B: own HS does not close      */

/* ---- Seat input invalid (SR-04, SR-06, DM-10, finding F-02) -----------
 * Invalid seat state: passenger off and lamp on at once (not latched).
 * Latched SS-02 (until power cycle) only if invalid lasts > 100 ms
 * (open, short, toggling). A normal seat change (role 6 debounce 20 ms)
 * passes without latching.                                              */
#define AFS_SEAT_LATCH_MS         100u

/* ---- Input from Role 6 (SWI-04) ---------------------------------------- */
#define AFS_INPUT_BAD_LIMIT       3u

/* ---- Watchdog (HWD 7.8, SWR-08) ---------------------------------------- */
#define AFS_WD_SERVICE_CYCLES     5u      /* service every 5th cycle (5 ms)      */
#define AFS_WD_MIN_GAP_MS         3u      /* > closed window 2.22 ms max         */
#define AFS_INT_WDT_MS            50u     /* SAM3X internal WDT, second layer    */

/* ---- CAN (HWD v0.7 7.9, IF-08, IF-09) ----------------------------------
 * One ID per channel (accepted by roles 3, 4 on 2026-12-14). Two nodes must
 * not send the same ID with different data. Low ID = high priority.      */
#define AFS_CAN_ID_CRASH_A        0x050u
#define AFS_CAN_ID_CRASH_B        0x051u
#define AFS_CAN_ID_STATUS_A       0x052u
#define AFS_CAN_ID_STATUS_B       0x053u
#define AFS_CAN_ID_MAIN_ECU       0x100u
#define AFS_CAN_TX_DLC            8u
#define AFS_CAN_RX_DLC            2u
#define AFS_CAN_STATUS_PERIOD_MS  10u     /* SR-17                               */
#define AFS_CAN_CRASH_REPEAT      2u      /* repeats after the first frame       */
#define AFS_CAN_CRASH_REPEAT_MS   10u
#define AFS_CAN_RX_TIMEOUT_MS     300u    /* HWD 7.9                             */
#define AFS_CAN_RX_BAD_LIMIT      3u
#define AFS_CAN_RX_MAX_PER_CYCLE  4u
#define AFS_A05_WINDOW_MS         20u     /* A-05: crash frames A and B agree    */

/* ---- Arduino Due pins (HWD 7.7) ---------------------------------------- */
#define PIN_SW_DRIVER             22      /* A: LS1   B: HS1                     */
#define PIN_SW_PASSENGER          23      /* A: LS2   B: HS2                     */
#define PIN_LAMP                  24      /* LAMP A / LAMP B, high = lamp on     */
#define PIN_WDI                   27      /* TPS3430 WDI                         */

#endif
