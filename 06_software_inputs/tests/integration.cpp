#include "DueInputs.h"
#include "Role6Output.h"
#include "fake_hal.h"
#include "out_app.h"
#include <cassert>
#include <cstdio>

void corruptStateForTest();
enum Case { Normal, Baby, Invalid, Memory, Missing, Watchdog, Supply };
static void scenario(Case test) {
    Circuit c;
    uint32_t t=1000;
    FakeHal ha(&c,CH_A,&t), hb(&c,CH_B,&t);
    OutApp a,b;
    inputs::Sample s={{2068,2068,3378,2048},{2068,2048}};
    if(test==Baby) s.a.seat=s.b.seat=814;
    if(test==Invalid) s.b.seat=0;
    auto boot=[&](uint8_t cause) {
        ha.cause=hb.cause=cause;
        role6Reset();
        a.init(&ha,CH_A); b.init(&hb,CH_B);
    };
    auto tick=[&](bool link) {
        ++t; ha.autoMain(); hb.autoMain();
        Role6Output o;
        role6Submit(s,a.mode()==MODE_ARMED && b.mode()==MODE_ARMED,link);
        role6GetOutput(&o);
        a.step(o); b.step(o); c.sample(t);
        return o;
    };
    ha.marker=hb.marker=0;
    boot(RST_POWER_ON);
    for(unsigned i=0;i<AFS_WDTEST_AT_MS+2u;++i) tick(true);
    assert(ha.marker==AFS_WDTEST_MARK && hb.marker==AFS_WDTEST_MARK);
    if(test==Watchdog) {
        for(unsigned i=0;i<AFS_WDTEST_MAX_MS+2u;++i) tick(true);
        assert(a.mode()==MODE_FAULT && b.mode()==MODE_FAULT);
        assert(!c.firedMs[0] && !c.firedMs[1]);
        return;
    }
    t+=10; // simulated reset, not a watchdog measurement
    boot(RST_EXTERNAL);
    if(test==Supply) ha.sup5=hb.sup5=0;
    if(test==Memory) corruptStateForTest();
    for(unsigned i=0;i<AFS_STARTUP_MS+2u;++i) {
        auto o=tick(test!=Missing);
        if(test==Normal && i<20) assert(o.seatState==1 && !o.faults6);
        assert(!o.fireCmd && !a.firedMask() && !b.firedMask());
    }
    assert(!c.firedMs[0] && !c.firedMs[1]);
    if(test==Supply) {
        assert(a.mode()==MODE_FAULT && b.mode()==MODE_FAULT);
        assert((a.ownFaults() & FLT_SELFTEST) && (b.ownFaults() & FLT_SELFTEST));
        return;
    }
    if(test==Memory || test==Missing) {
        unsigned bit=test==Memory ? F6_MEMORY : F6_CROSSLINK;
        assert((a.role6Faults() & bit) && (b.role6Faults() & bit));
        for(int i=0;i<10;++i) assert(!tick(test!=Missing).fireCmd);
        assert(!a.firedMask() && !b.firedMask());
        return;
    }
    assert(a.mode()==MODE_ARMED && b.mode()==MODE_ARMED);
    assert(bool(a.safeStates() & SS_02)==(test==Invalid));
    assert(bool(b.safeStates() & SS_02)==(test==Invalid));
    s.a.accel=2268; s.b.accel=1668; s.a.pressure=3500;
    unsigned expected=test==Normal ? BIT_BOTH : BIT_DRIVER;
    for(int i=1;i<=4;++i) {
        auto o=tick(true);
        assert(o.fireCmd==(i<3 ? 0u : expected));
        assert(a.firedMask()==(i<4 ? 0u : expected));
        assert(b.firedMask()==a.firedMask());
    }
    assert(c.firedMs[0]>0 && (c.firedMs[1]>0)==(test==Normal));
}
int main() {
    inputs::beginInputs();
    auto a=inputs::readA(); auto b=inputs::readB();
    assert(bits==12 && a.accel==100 && a.gyro==101 && a.pressure==102 && a.seat==110);
    assert(b.accel==100 && b.seat==108);
    puts("PASS DueInputs  host ADC stub and pin mapping");
    scenario(Normal); puts("PASS combined  reset, seat settling, request tick 3, confirmation tick 4");
    scenario(Baby); puts("PASS combined  baby seat suppression");
    scenario(Invalid); puts("PASS combined  invalid seat and SS-02");
    scenario(Memory); puts("PASS combined  memory fault on both receivers");
    scenario(Missing); puts("PASS combined  missing sample on both receivers");
    scenario(Watchdog); puts("PASS combined  missing watchdog reset enters FAULT");
    scenario(Supply); puts("PASS combined  invalid supply enters FAULT");
    return 0;
}
