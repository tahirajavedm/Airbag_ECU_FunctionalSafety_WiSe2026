#pragma once
// Host-only pin identifiers. No Arduino library or physical I/O.
enum { A0=0, A1=1, A2=2, A8=8, A10=10 };
static int bits;
inline void analogReadResolution(int n) { bits=n; }
inline int analogRead(int pin) { return 100+pin; }
