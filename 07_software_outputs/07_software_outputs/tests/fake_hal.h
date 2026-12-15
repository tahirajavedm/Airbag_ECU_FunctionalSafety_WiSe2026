/* ==========================================================================
 * File   : fake_hal.h
 * Purpose: PC test double. A shared Circuit models the 2oo2 output stage
 *          and read-back dividers of HWD 7.6 (HS/LS nodes, lamp node).
 *          One FakeHal per channel (A drives LS, B drives HS).
 *          Fault injection: stuck switches, ADC overrides, broken lamp.
 * ========================================================================== */
#ifndef FAKE_HAL_H
#define FAKE_HAL_H

#include <vector>
#include <deque>
#include <cstring>
#include "afs_types.h"
#include "afs_config.h"
#include "can_comm.h"

/* ADC codes from HWD 7.6 */
#define CODE_HS_ON    2700u
#define CODE_LS_MID   1650u
#define CODE_LS_LOW    124u   /* approx. 0.2 V node */
#define CODE_LAMP_ON   124u
#define CODE_LAMP_OFF 2050u

struct Circuit {
    bool hs[AB_COUNT]  = {false, false};
    bool ls[AB_COUNT]  = {false, false};
    bool lampA = false, lampB = false;
    int  stuckHs[AB_COUNT] = {-1, -1};      /* -1 none, 0 stuck off, 1 stuck on */
    int  stuckLs[AB_COUNT] = {-1, -1};
    int  ovHs[AB_COUNT]    = {-1, -1};      /* ADC override, -1 none */
    int  ovLs[AB_COUNT]    = {-1, -1};
    bool lampBroken = false;
    int  ovLamp = -1;                       /* lamp node ADC override */
    long firedAt[AB_COUNT] = {-1, -1};
    long firedMs[AB_COUNT] = {0, 0};        /* total ms with current flowing */

    bool hsEff(uint8_t ab) const { return stuckHs[ab] < 0 ? hs[ab] : stuckHs[ab] == 1; }
    bool lsEff(uint8_t ab) const { return stuckLs[ab] < 0 ? ls[ab] : stuckLs[ab] == 1; }
    bool fired(uint8_t ab) const { return hsEff(ab) && lsEff(ab); }
    uint16_t hsNode(uint8_t ab) const {
        return ovHs[ab] >= 0 ? (uint16_t)ovHs[ab] : (hsEff(ab) ? CODE_HS_ON : 0u);
    }
    uint16_t lsNode(uint8_t ab) const {
        if (ovLs[ab] >= 0) return (uint16_t)ovLs[ab];
        if (hsEff(ab)) return lsEff(ab) ? CODE_LS_LOW : CODE_LS_MID;
        return lsEff(ab) ? CODE_LS_LOW : 0u;            /* "LS only" looks like off */
    }
    uint16_t lampNode() const {
        if (ovLamp >= 0) return (uint16_t)ovLamp;
        return (!lampBroken && (lampA || lampB)) ? CODE_LAMP_ON : CODE_LAMP_OFF;
    }
    void sample(uint32_t t) {
        for (uint8_t ab = 0; ab < AB_COUNT; ab++) {
            if (fired(ab)) { if (firedAt[ab] < 0) firedAt[ab] = (long)t; firedMs[ab]++; }
        }
    }
};

struct CanMsg { uint32_t id; uint8_t d[8]; uint8_t len; uint32_t t; };

class FakeHal : public AfsHal {
public:
    Circuit  *c;
    uint8_t   ch;
    uint32_t *t;
    uint32_t  wdiPulses = 0, intKicks = 0, lastDelayUs = 0;
    std::vector<uint32_t> wdiTimes;
    std::vector<CanMsg>   tx;
    std::deque<CanMsg>    rx;
    /* Start after a passed watchdog test (marker set, external reset).
     * Cold start: cause = RST_POWER_ON, marker = 0. */
    uint8_t   cause  = RST_EXTERNAL;
    uint32_t  marker = AFS_WDTEST_MARK;
    uint16_t  ref = 2541, sup5 = 3102, supFire = 2950;
    bool      mainEcuAuto = true;
    uint8_t   mainAlive = 0;
    uint32_t  lastMain = 0;

    FakeHal(Circuit *circ, uint8_t channel, uint32_t *time) : c(circ), ch(channel), t(time) {}

    uint32_t nowMs() override { return *t; }
    void delayUs(uint16_t us) override { lastDelayUs = us; c->sample(*t); }
    void setSwitch(uint8_t ab, bool on) override {
        if (ch == CH_A) c->ls[ab] = on; else c->hs[ab] = on;
        if (c->fired(ab) && c->firedAt[ab] < 0) c->firedAt[ab] = (long)*t;
    }
    void setLamp(bool on) override { if (ch == CH_A) c->lampA = on; else c->lampB = on; }
    void pulseWdi() override { wdiPulses++; wdiTimes.push_back(*t); }
    void kickInternalWdt() override { intKicks++; }
    uint16_t adcRbHs(uint8_t ab) override { return c->hsNode(ab); }
    uint16_t adcRbLs(uint8_t ab) override { return c->lsNode(ab); }
    uint16_t adcRbLamp() override { return c->lampNode(); }
    bool canSend(uint32_t id, const uint8_t *d, uint8_t len) override {
        CanMsg m; m.id = id; m.len = len; m.t = *t; std::memcpy(m.d, d, 8); tx.push_back(m); return true;
    }
    bool canReceive(uint32_t *id, uint8_t *d, uint8_t *len) override {
        if (rx.empty()) return false;
        CanMsg m = rx.front(); rx.pop_front();
        *id = m.id; *len = m.len; std::memcpy(d, m.d, 8); return true;
    }

    uint8_t  resetCause() override { return cause; }
    uint32_t readMarker() override { return marker; }
    void     writeMarker(uint32_t v) override { marker = v; }
    uint16_t adcRef() override { return ref; }
    uint16_t adcSupply5V() override { return sup5; }
    uint16_t adcFiringSupply() override { return supFire; }

    /* main ECU message 0x100: B0 alive, B1 CRC */
    void pushMain(uint8_t alive, bool badCrc = false, uint8_t len = 2, uint32_t id = AFS_CAN_ID_MAIN_ECU) {
        CanMsg m; std::memset(m.d, 0, 8); m.id = id; m.len = len; m.t = *t;
        m.d[0] = alive; m.d[1] = afsCrc8(m.d, 1);
        if (badCrc) m.d[1] ^= 0x5A;
        rx.push_back(m);
    }
    void autoMain() {
        if (mainEcuAuto && (*t - lastMain) >= 100) {
            lastMain = *t; pushMain(mainAlive); mainAlive = (uint8_t)((mainAlive + 1) & 0x0F);
        }
    }
    std::vector<CanMsg> sent(uint32_t id) const {
        std::vector<CanMsg> v; for (const CanMsg &m : tx) if (m.id == id) v.push_back(m); return v;
    }
};

#endif
