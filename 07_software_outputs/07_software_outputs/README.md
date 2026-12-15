# 7 Software: outputs, CAN and modes

**Deliverables:** Operating modes, outputs, warning lamp, output readback, watchdog code, CAN frame, send/read, module design and flowcharts, module tests

**Dependencies:** Waits for: 3 and 4. Coordinates with 6.

**Owner:** Sakshi Chatane

**Status:** v0.6 in review (reviewer: role 6, Shivani). F-02 and F-04 fixed, OP-04, OP-05, OP-08, OP-11 closed (15 Dec).

**Rules**
- Use the common Word template (folder 01_management/template).
- Name files `[DocID]_[Title]_v[version].docx`, for example `HARA_Airbag_ECU_v0.1.docx`.
- Label items with IDs (SG-01, SR-01, TC-01).

## Content
| Path | Content |
|---|---|
| `docs/SWD-OUT_Airbag_ECU_v0.6.docx` | Module design SWM-06 to SWM-11, CAN frames, trace, module test results |
| `docs/Role7_trace_rows.xlsx` | Rows for the trace matrix and the document list (role 1 copies them in) |
| `docs/fig/` | Figures (Graphviz `.dot` source and `.png`) |
| `firmware/AirbagECU_Out/` | Arduino Due code. Same code on both boards |
| `tests/test_out.cpp` | Module tests MT-07-01 to MT-07-53 (part of TC-22, TC-25) |
| `tests/fake_hal.h` | PC model of the 2oo2 output stage (HWD 7.6) with fault injection |
| `tests/run_tests.sh` | Builds and runs the tests (lab and target build), measures coverage |
| `tests/coverage_gaps.md` | Written reason for each branch not covered (VVP 7.3) |
| `tests/results/` | Test reports (lab and target build, with coverage gap reasons), coverage summary. Detailed html coverage: run `run_tests.sh` |

## Modules
| ID | File | Function |
|---|---|---|
| SWM-06 | output_driver.cpp | Own airbag switches, fire pulse, warning lamp |
| SWM-07 | output_readback.cpp | Read-back of HS, LS and lamp nodes |
| SWM-08 | watchdog_handler.cpp | Checkpoints, TPS3430 service every 5 ms |
| SWM-09 | can_comm.cpp | Crash frame, status frame, main ECU check |
| SWM-10 | mode_manager.cpp, out_app.cpp | STARTUP, ARMED, CRASH, FAULT, self-test |
| SWM-11 | fault_manager.cpp | Faults to safe states SS-01 to SS-04, lamp |

## Build and upload (Arduino Due)
1. Arduino IDE: board package "Arduino SAM Boards (Due)", library `due_can`.
2. In `AirbagECU_Out.ino` set `AFS_CHANNEL`: `CH_A` for Due 1 (low side), `CH_B` for Due 2 (high side).
3. Upload. Serial Monitor 115200 baud. Demo commands without Role 6 code: `d` `p` `a` crash, `b` baby seat, `i` seat invalid, `r` sensor range fault, `l` plausibility fault, `x` corrupted command, `s` status.

## Module tests
```
pip install gcovr
./tests/run_tests.sh
```
Result SW 0x05: 53 of 53 passed (lab and target build). Statement coverage 100 %, branch coverage 98.5 % (6 defensive branches, reasons in `tests/coverage_gaps.md`).

## Interface to Role 6
No UART between role 6 and role 7 (OP-08): both run on the same board and exchange `Role6Output` by a function call. The UART cross link between the boards is SWM-12 (role 6).
Seat input invalid (F-02): passenger off and lamp on at once; SS-02 latched only if invalid lasts > 100 ms.

Role 6 implements `void role6GetOutput(Role6Output *o)` (struct in `afs_types.h`): `fireCmd`, `fireCmdInv` (= ~fireCmd), `seatState` (0 none, 1 baby seat, 2 invalid), `faults6` (bit0 range, bit1 plausibility, bit2 seat invalid, bit3 memory, bit4 cross link).

## CAN (role 7 owns IF-08, IF-09; IDs accepted in HWD v0.7)
| Frame | ID | Timing |
|---|---|---|
| Crash frame channel A / B | 0x050 / 0x051 | At the firing decision, 2 repeats every 10 ms |
| Status frame channel A / B | 0x052 / 0x053 | 10 ms |
| Main ECU (RX) | 0x100, 2 byte | 100 ms, timeout 300 ms |

One ID per channel: two nodes sending the same ID with different data collide on CAN.

Crash frame rule (F-04): the crash frame follows a real firing. It is blocked only by a plausibility fault (no valid crash decision). CAN loss never blocks firing (OP-04).

**A-08 (main ECU rule, SRS v0.4; A-05 in HWD 7.16):** a crash event is valid only if 0x050 and 0x051 are both valid (CRC, alive counter, channel bit), both report a fired airbag and arrive within 20 ms of each other. Check function: `a05CrashEvent()` in `can_comm.cpp` (for the PC main ECU of role 8).

## Watchdog start-up (HWD v0.7 7.8)
`setup()` serves WDI first (first falling edge within 9.35 ms after the reset delay). Then every 5 ms, also during the start-up.

## Power-on self-test (SR-11 v0.5)
1. Watchdog test (cold start): marker in backup register GPBR[0], stop serving the TPS3430. It must reset the controller within 12.65 ms. Next start: marker + reset cause "external" = passed.
2. Supply test: LM4040 reference, 5 V and firing supply by ADC.
3. Lamp test, output read-back, HS test (channel B).
4. ARMED after 2.5 s. Power-on to armed: 2.95 s worst case (SRS 7.7: 3 s).
