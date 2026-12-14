#include "Inputs.h"
#include <stdio.h>
#include <stdlib.h>
using namespace inputs;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n",__LINE__,#x); exit(1); } } while (0)

const Sample idle = {{2068,2068,3378,2048},{2068,2048}};
const Sample hit = {{2268,2068,3500,2048},{1668,2048}};
Result run(State& state, Sample s, int ticks) {
    Result r = {};
    for (int i=0; i<ticks; ++i) r=step(state,s,true);
    return r;
}

int main() {
    CHECK(qualifies(true,false,true,true));
    CHECK(!qualifies(false,false,true,true));
    CHECK(!qualifies(true,true,true,true));
    CHECK(!qualifies(true,false,false,true));
    CHECK(!qualifies(true,false,true,false));
    puts("PASS SWM-03  four independent vote conditions");
    // SR-11 / TC-13: simulate the SWM-10 inhibit during startup.
    State startup;
    for (int tick=0; tick<25; ++tick) {
        Result blocked=step(startup,hit,false);
        CHECK(!blocked.driver && !blocked.passenger);
    }
    for (int tick=1; tick<=3; ++tick) {
        Result ready=step(startup,hit,true);
        CHECK(ready.driver==(tick==3) && ready.passenger==(tick==3));
    }
    Result inhibited=step(startup,hit,false);
    CHECK(!inhibited.driver && !inhibited.passenger);
    puts("PASS TC-13  startup inhibit, fresh votes and re-inhibit (host only)");
    State state;
    for (int i=0; i<=4095; ++i) {
        Sample s=idle;
        s.a.accel=i;
        CHECK(step(state,s,true).rangeFault == (i<350 || i>3790));
        s=idle; s.b.accel=i;
        CHECK(step(state,s,true).rangeFault == (i<350 || i>3790));
        s=idle; s.a.gyro=i;
        CHECK(step(state,s,true).rangeFault == (i<260 || i>3880));
        s=idle; s.a.pressure=i;
        CHECK(step(state,s,true).rangeFault == (i<100 || i>3990));
        CHECK(seatCode(i)==((i>=560 && i<=1120)?1:(i>=1800 && i<=2300)?2:0));
    }
    puts("PASS TC-01/02/03/24  4096 codes per range and seat decoder");
    CHECK(!run(state,idle,21).driver);
    Sample minor={{2267,2068,3378,2048},{1670,2048}};
    CHECK(!run(state,minor,4).driver);
    CHECK(!run(state,hit,2).driver);
    CHECK(!step(state,hit,false).driver);
    CHECK(!run(state,hit,2).driver);
    Result r=step(state,hit,true);
    CHECK(r.driver && r.passenger);
    puts("PASS TC-04/06/07  threshold, three ticks and mode inhibit");
    Sample bad=hit;
    bad.b.accel=1669; // within tolerance but one count below B's threshold
    CHECK(step(state,bad,true).disagreement);
    bad.b.accel=2068;
    CHECK(step(state,bad,true).disagreement);
    CHECK(!run(state,hit,2).driver);
    bad=hit; bad.a.pressure=3378;
    CHECK(step(state,bad,true).disagreement);
    bad=hit; bad.a.gyro=2269;
    CHECK(step(state,bad,true).disagreement);
    bad=hit; bad.b.accel=1588;
    CHECK(!step(state,bad,true).disagreement);
    --bad.b.accel;
    CHECK(step(state,bad,true).disagreement);
    puts("PASS TC-11  axis, tolerance, pressure and gyro checks");
    for (int crash=0; crash<2; ++crash)
    for (int seat=0; seat<3; ++seat)
    for (int fault=0; fault<2; ++fault) {
        Sample s=crash?hit:idle;
        s.a.seat=s.b.seat=seat==0?0:seat==1?814:2048;
        if (fault) s.a.accel=4095;
        State fresh;
        run(fresh,idle,21);
        r=run(fresh,s,21);
        CHECK(r.driver==(crash && !fault));
        CHECK(r.passenger==(r.driver && seat==2));
        CHECK(r.seatFault==(seat==0));
    }
    puts("PASS TC-05/10/20/23  12 crash x seat x range-fault cases");
    run(state,hit,21);
    bad=hit; bad.a.seat=814;
    r=step(state,bad,true);
    CHECK(r.driver && r.seatFault && !r.passenger);
    bad.b.seat=814;
    for(int i=0;i<30;++i) CHECK(step(state,i%2?hit:bad,true).seatFault);
    CHECK(run(state,hit,19).seatFault);
    CHECK(!step(state,hit,true).seatFault);
    puts("PASS TC-09  mismatch, bounce and 20 ms elapsed");
    for(int bit=0;bit<32;++bit) {
        State corrupt=state;
        corrupt.word ^= uint32_t(1)<<bit;
        r=step(corrupt,hit,true);
        CHECK(r.memoryFault && !r.driver && !r.passenger);
        CHECK(step(corrupt,idle,true).memoryFault);
        corrupt=state;
        corrupt.inverse ^= uint32_t(1)<<bit;
        CHECK(step(corrupt,hit,true).memoryFault);
    }
    puts("PASS TC-22  64 single-bit injections, persistent inhibit");
    return 0;
}
