#include "Role6Output.h"
#include <assert.h>
#include <stdio.h>
void corruptStateForTest();
int main() {
    inputs::Sample pair={{2268,2068,3500,2048},{1668,2048}};
    Role6Output o;
    auto tick=[&](bool enabled, bool link) {
        role6Submit(pair,enabled,link);
        role6GetOutput(&o);
        assert((o.fireCmd ^ o.fireCmdInv)==255);
    };
    role6Reset();
    for(int i=0;i<10;++i) tick(false,true);
    role6Reset(); // watchdog restart, no retained qualification time
    for(int i=0;i<2500;++i) {
        tick(false,true);
        assert(!o.fireCmd && !o.faults6);
        assert(o.seatState==(i<20 ? SEAT_BABY : SEAT_NONE));
    }
    assert(!o.fireCmd && o.seatState==SEAT_NONE && !o.faults6);
    for(int i=1;i<=8;++i) {
        tick(true,true);
        assert(o.fireCmd==(i<3 ? 0 : BIT_BOTH));
    }
    assert(o.fireCmd==BIT_BOTH);
    role6GetOutput(&o);
    assert(!o.fireCmd && (o.faults6 & F6_CROSSLINK));
    pair.a.seat=pair.b.seat=814;
    tick(true,true);
    assert(!o.fireCmd);
    for(int i=0;i<20;++i) tick(true,true);
    assert(o.fireCmd==BIT_DRIVER && o.seatState==SEAT_BABY && !o.faults6);
    pair.b.accel=2068;
    tick(true,true);
    assert(!o.fireCmd && o.faults6==F6_PLAUSIBILITY);
    pair.a.accel=4095;
    tick(true,true);
    assert(!o.fireCmd && o.faults6==F6_SENSOR_RANGE);
    tick(true,false);
    assert(!o.fireCmd && (o.faults6 & F6_CROSSLINK));
    role6Reset();
    pair.a.seat=0;
    tick(false,true);
    assert(o.seatState==SEAT_INVALID && (o.faults6 & F6_SEAT_INVALID));
    pair.a.seat=2048;
    tick(false,true);
    assert(o.seatState==SEAT_INVALID && (o.faults6 & F6_SEAT_INVALID));
    role6Reset();
    corruptStateForTest();
    for(int i=0;i<2500;++i) {
        tick(false,true);
        assert(!o.fireCmd && (o.faults6 & 0x08u));
    }
    puts("PASS SWI-03/04/07  reset, seat debounce, vote timing, link and memory bit 3");
    role6GetOutput(&o);
    assert((o.faults6 & (F6_MEMORY|F6_CROSSLINK))==(F6_MEMORY|F6_CROSSLINK));
    assert(!o.fireCmd);
    puts("PASS SWI-07  memory fault retained on missing pair");
    return 0;
}
