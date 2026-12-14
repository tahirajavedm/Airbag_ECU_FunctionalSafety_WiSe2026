#pragma once
#include <stdint.h>

namespace inputs {
// Lab model only. One paired sample per 1 ms tick.
struct ChannelA { int accel, gyro, pressure, seat; };
struct ChannelB { int accel, seat; };
struct Sample { ChannelA a; ChannelB b; };
struct Result {
    bool initialSeatPending;
    bool driver, passenger; // SWI-04 simulated requests
    bool rangeFault, disagreement, seatFault, memoryFault; // SWI-07
};

inline bool within(int value, int low, int high) {
    return value >= low && value <= high;
}

// SWM-04. Zero means invalid. No permission during a transition.
inline int seatCode(int raw) {
    if (within(raw, 560, 1120)) return 1;
    return within(raw, 1800, 2300) ? 2 : 0;
}

// SWM-05. Protect all state retained across ticks.
struct State {
    uint32_t word = 0;
    uint32_t inverse = UINT32_MAX;
    bool valid() const { return (word ^ inverse) == UINT32_MAX; }
};

// SWM-03. Isolate the vote so each condition can be tested independently.
inline bool qualifies(bool enabled, bool disagreement, bool impactA, bool impactB) {
    return enabled && !disagreement && impactA && impactB;
}

// SR-11: SWM-10 supplies enabled. Keep it false until the full self-test
// (including watchdog and supply monitor) passes and the mode permits requests.
inline Result step(State& state, const Sample& s, bool enabled) {
    Result r = {};
    if (!state.valid()) {
        r.memoryFault = true;
        return r; // retain evidence until reinitialization
    }
    int previous = state.word & 3u;
    int stable = (state.word >> 2) & 31u;
    int streak = (state.word >> 7) & 3u;

    // SWM-01. HWD 7.4.1, inclusive 12-bit codes.
    r.rangeFault = !within(s.a.accel,350,3790) || !within(s.b.accel,350,3790)
        || !within(s.a.gyro,260,3880) || !within(s.a.pressure,100,3990);

    // SWM-02. Normalize B's reversed axis and double sensitivity.
    // Remaining constants are synthetic test stimuli, not vehicle calibration.
    if (!r.rangeFault) {
        int a = s.a.accel - 2068;
        int b = 2068 - s.b.accel;
        bool impactA = a >= 200;
        bool impactB = b >= 400;
        bool pressureRise = s.a.pressure >= 3500;
        bool frontal = within(s.a.gyro,1868,2268);
        r.disagreement = !within(2*a-b,-80,80) || impactA != impactB
            || impactA != pressureRise || (impactA && !frontal);
        // SWM-03. Both channels must qualify on three consecutive ticks.
        if (qualifies(enabled, r.disagreement, impactA, impactB)) {
            if (streak < 3) ++streak;
        } else {
            streak = 0;
        }
    } else {
        streak = 0;
    }

    int seat = seatCode(s.a.seat);
    if (seat != seatCode(s.b.seat)) seat = 0;
    if (!seat || seat != previous) stable = 0;
    else if (stable < 20) ++stable;
    // Bit 9 records completion of the first debounce since reset.
    bool qualified = (state.word & 512u) || stable == 20;
    r.initialSeatPending = !qualified && seat != 0;
    r.seatFault = stable < 20 && !r.initialSeatPending;
    r.driver = streak == 3;
    r.passenger = r.driver && stable == 20 && seat == 2;
    state.word = uint32_t(seat | (stable << 2) | (streak << 7) | (qualified ? 512 : 0));
    state.inverse = ~state.word;
    return r;
}
}
