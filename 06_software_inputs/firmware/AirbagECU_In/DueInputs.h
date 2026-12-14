#pragma once
#include <Arduino.h>
#include "Inputs.h"

namespace inputs {
inline void beginInputs() { analogReadResolution(12); }
// Call only the reader for the local Due. HWD 7.7.
inline ChannelA readA() {
    return {int(analogRead(A0)), int(analogRead(A1)), int(analogRead(A2)), int(analogRead(A10))};
}
inline ChannelB readB() {
    return {int(analogRead(A0)), int(analogRead(A8))};
}
}
