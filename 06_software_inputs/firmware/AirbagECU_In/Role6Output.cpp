#include "Role6Output.h"

// Single-threaded lab model. Consume one synchronized pair per tick.
namespace {
inputs::State state;
Role6Output pending;
bool fresh = false;
}

// Only at boot or a simulated board reset, never for fault recovery in a tick.
void role6Reset() {
    state = inputs::State{};
    fresh = false;
}

#ifdef ROLE6_HOST_TEST
void corruptStateForTest() { state.inverse ^= 1u; }
#endif

void role6Submit(const inputs::Sample& pair, bool enabled, bool linkOk) {
    fresh = false;
    if (!linkOk) return;
    const auto r = inputs::step(state, pair, enabled);
    pending.fireCmd = (r.driver ? BIT_DRIVER : 0u) |
                      (r.passenger ? BIT_PASSENGER : 0u);
    pending.fireCmdInv = uint8_t(~pending.fireCmd);
    pending.seatState = (r.memoryFault || r.seatFault) ? SEAT_INVALID :
                        (r.initialSeatPending || inputs::seatCode(pair.a.seat)==1 ? SEAT_BABY : SEAT_NONE);
    pending.faults6 = (r.rangeFault ? F6_SENSOR_RANGE : 0u) |
                      (r.disagreement ? F6_PLAUSIBILITY : 0u) |
                      (r.seatFault ? F6_SEAT_INVALID : 0u) |
                      (r.memoryFault ? F6_MEMORY : 0u);
    fresh = true;
}

void role6GetOutput(Role6Output *o) {
    if (fresh) {
        *o = pending;
        fresh = false;
        return;
    }
    // Break both timers without clearing memory fault evidence.
    if (state.valid()) state = inputs::State{};
    *o = {0, 0xff, SEAT_INVALID, uint8_t(F6_CROSSLINK | F6_SEAT_INVALID |
          (state.valid() ? 0u : F6_MEMORY))};
}
