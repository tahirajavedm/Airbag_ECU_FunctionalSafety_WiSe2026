# Role 7 module test report (TC-25, TC-22)

Software version 0x05, fire pulse 1000 ms. PC, g++, FakeHal circuit model.  
Result: **53 of 53 passed**

| ID | SR | Test | Result |
|---|---|---|---|
| MT-07-01 | SR-11 | Power-up: STARTUP, own switches off, lamp on | PASS |
| MT-07-02 | SR-11 | Channel A: ARMED after 2500 ms start-up, lamp off | PASS |
| MT-07-03 | SR-18 | Transition table: 16 mode pairs as SWA 7.5 | PASS |
| MT-07-04 | SR-18 | FAULT latched; CRASH leaves only to FAULT | PASS |
| MT-07-05 | SR-11 | Channel B: HS test of both airbags (50 us) passes, then ARMED | PASS |
| MT-07-06 | SR-11 | Channel B: HS does not close in the test -> self-test fault, FAULT | PASS |
| MT-07-07 | SR-10, SR-11 | Channel B: HS test finds LS stuck on (channel A) -> FAULT | PASS |
| MT-07-08 | SR-11 | Lamp test fails (lamp broken) -> lamp + self-test fault, FAULT | PASS |
| MT-07-09 | SR-01, SR-07 | Channel A: driver command 2 cycles -> LS1 on, CRASH, <= 2 ms | PASS |
| MT-07-10 | SR-03 | Single or changing commands (glitch) do not fire | PASS |
| MT-07-11 | SR-07 | Pulse length as set, then off; CRASH latched, no 2nd firing | PASS |
| MT-07-12 | SR-02, SR-04, SR-06 | Baby seat: passenger never on; invalid > 100 ms -> SS-02 latched | PASS |
| MT-07-13 | SR-18, SR-20 | Corrupted command: 1 ignored, 3 -> FAULT; never fires | PASS |
| MT-07-14 | SR-10 | Read-back classes at the band limits (HWD 7.6 codes) | PASS |
| MT-07-15 | SR-10 | Channel A: airbag FIRED with own LS off (LS stuck) -> FAULT at once | PASS |
| MT-07-16 | SR-03, SR-10 | Channel A: other channel HS on alone: 10 ms tolerated, then FAULT | PASS |
| MT-07-17 | SR-01, SR-07 | Channel A follows channel B within 10 ms: fires, no fault | PASS |
| MT-07-18 | SR-10 | Channel B: own HS stuck on in ARMED -> FAULT after 2 cycles | PASS |
| MT-07-19 | SR-10 | Invalid read-back value: 1 cycle ignored, 2 cycles -> FAULT | PASS |
| MT-07-20 | SR-10 | Channel A fires, channel B never closes -> not confirmed, SS-03 | PASS |
| MT-07-21 | SR-10 | Channel B: own HS does not close during pulse -> not confirmed | PASS |
| MT-07-22 | SR-04 | CRASH: other channel drives passenger HS, A suppresses: no fault | PASS |
| MT-07-23 | SR-18 | Fault to safe state mapping as SCD 7.6 | PASS |
| MT-07-24 | SR-12, SR-18 | Plausibility fault: outputs off + FAULT + lamp in same cycle | PASS |
| MT-07-25 | SR-12, SR-14, SR-15 | F-04: stored range fault, later crash: fires and sends crash frame | PASS |
| MT-07-26 | SR-20 | Corrupt mode / fault store -> FLT_MEMORY, FAULT (TC-22) | PASS |
| MT-07-27 | SR-16, SR-17 | CRC-8 SAE J1850 check value 0x4B | PASS |
| MT-07-28 | SR-17 | Status frame 0x052/0x053 every 10 ms, alive +1, CRC, content | PASS |
| MT-07-29 | SR-14 | Crash frame 0x050 at decision cycle, 3 frames 10 ms apart | PASS |
| MT-07-30 | SR-15 | No crash frame without crash; blocked by plausibility fault | PASS |
| MT-07-31 | SR-16 | Main ECU missing 300 ms: CAN fault, lamp, SS-04; firing still works | PASS |
| MT-07-32 | SR-16 | RX checks: DLC, CRC, alive, range, foreign ID; 3 bad -> fault | PASS |
| MT-07-33 | SR-16 | RX bounded: max 4 messages read per cycle | PASS |
| MT-07-34 | SR-19 | Watchdog serviced every 5th cycle (5 ms, inside 2.22..9.35 ms) | PASS |
| MT-07-35 | SR-19 | Wrong checkpoint order or missing checkpoint: no service, latched | PASS |
| MT-07-36 | SR-19 | Cycle overrun (4 ms) -> flow fault, FAULT, no more service | PASS |
| MT-07-37 | SR-01, SR-02 | 2 boards: both command crash -> both airbags fire, 2 crash frames | PASS |
| MT-07-38 | SR-03 | 2 boards: only channel A decides crash -> no airbag fires (2oo2) | PASS |
| MT-07-39 | SR-04, SR-01 | 2 boards: baby seat -> driver fires, passenger never | PASS |
| MT-07-40 | SR-03 | Output driver: empty firing mask switches nothing | PASS |
| MT-07-41 | SR-19 | Watchdog served every 5 ms also in STARTUP (HS test included) | PASS |
| MT-07-42 | SR-15 | A-05: crash event only if 0x050 and 0x051 agree within 20 ms | PASS |
| MT-07-43 | SR-11 | Cold start: watchdog test sets marker and stops WDI service | PASS |
| MT-07-44 | SR-11 | Start after watchdog reset (marker + external reset): passed | PASS |
| MT-07-45 | SR-11 | No reset within 20 ms -> watchdog test failed, FAULT, service again | PASS |
| MT-07-46 | SR-11 | Marker set but reset from internal WDT / power-on -> test failed | PASS |
| MT-07-47 | SR-11 | Supply test: LM4040 reference, 5 V, firing supply at window limits | PASS |
| MT-07-48 | SR-11 | 2 boards, cold start: both run the test, then pass after reset | PASS |
| MT-07-49 | SR-20, SR-10 | Robustness: other corrupt copies, long faults, counter limits | PASS |
| MT-07-50 | SR-01, SR-10 | 2 boards: channel B decides first, channel A follows in 3 ms | PASS |
| MT-07-51 | SR-04, SR-05, SR-06 | F-02: seat change while driving (20 ms invalid) is not latched | PASS |
| MT-07-52 | SR-14, SR-15 | F-04 with 2 boards: range fault stored, crash -> A-08 crash event | PASS |
| MT-07-53 | SR-06, SR-15 | Seat fault flag alone; plausibility fault after a crash stops repeats | PASS |

## Coverage gaps and reasons (VVP v0.6 7.3)

Target: 100 % statement and 100 % branch coverage of the safety-related code. Statement coverage is 100 %. The branches below are not reached. Each one is a defensive guard that the design makes unreachable with the current constants. They stay in the code as defence in depth.

| File, line | Condition (branch not taken) | Reason |
|---|---|---|
| out_app.cpp, STARTUP to ARMED condition (2 branches) | `m_wdTest == WDT_DONE` or `m_supplyTested` still false at 2500 ms | The watchdog test ends after at most 20 ms (reset or fault). The supply test runs at 40 ms. Both are done long before 2500 ms. The guard keeps the order safe if the times are changed. |
| out_app.cpp, same condition (2 branches) | Channel B with an HS test not done at 2500 ms | The HS tests run at 20 ms and 30 ms. Same reason as above. |
| out_app.cpp, fire confirmation counter | `m_confirmCnt < 0xFF` false (counter full) | At 2 equal commands the mode changes to CRASH, so the counter never passes 2. Saturation guard against overflow. |
| watchdog_handler.cpp, service condition | 5th cycle reached but less than 3 ms since the last service | With a 1 ms cycle 5 cycles take at least 4 ms. The guard keeps the service out of the closed window (2.22 ms) if the cycle time is ever shortened. |
