# 6 Software: inputs and logic

**Deliverables:** Module design and flowcharts, sensor reading, firing and baby seat logic, memory safety, module tests

**Dependencies:** Waits for: 3 and 4. Coordinates with 7.

**Owner:** Shivani Rajendraprasad Dimri

**Status:** [SWI6 v0.3](docs/SWI6_Airbag_ECU_v0.3.docx) is in review with Role 7 on [#6](https://github.com/tahirajavedm/Airbag_ECU_FunctionalSafety_WiSe2026/issues/6). Role 6 software v0.2 passed all 18 host groups with SWD-OUT v0.6 on 16 Dec 2026.

## Content

| Path | Content |
|---|---|
| [docs](docs/) | SWI6 report and [trace rows](docs/Role6_trace_rows.xlsx) |
| [docs/fig](docs/fig/) | Module, startup and cycle diagrams |
| [firmware/AirbagECU_In](firmware/AirbagECU_In/) | Role 6 source modules for the lab model |
| [tests](tests/) | Module, adapter and integration tests |
| [tests/results](tests/results/) | Test results and coverage |

## Review updates (16 Dec 2026)

**OP-08 closed.** Roles 6 and 7 run on the same board. Role 7 calls `role6GetOutput()` directly. UART belongs to SWM-12, the Role 6 cross-link between boards. The host supplies paired samples and link status. Physical UART implementation and timing are outside the simulation scope. See [#13](https://github.com/tahirajavedm/Airbag_ECU_FunctionalSafety_WiSe2026/issues/13).

**OP-11 aligned for Role 6.** The [trace workbook](docs/Role6_trace_rows.xlsx) follows SWA v0.5 and VVP v0.6. SR-21 applies across all modules and hardware. TC-25 covers module testing and TC-26 is a separate project check.

**F-02 closed in Role 7.** SWD-OUT v0.6 suppresses the passenger request immediately on invalid input. A brief transition does not latch SS-02. Persistent invalidity beyond 100 ms does. See [#15](https://github.com/tahirajavedm/Airbag_ECU_FunctionalSafety_WiSe2026/issues/15).

**F-04 implemented in Role 7.** In v0.6 a stored range fault alone no longer blocks the crash frame after a valid event. A plausibility fault still blocks it. Role 3 confirmation of the SR-15 wording is tracked in [#10](https://github.com/tahirajavedm/Airbag_ECU_FunctionalSafety_WiSe2026/issues/10).

SWI6 v0.3 records the earlier v0.5 test baseline. The current runner uses the nested Role 7 v0.6 folder at commit ddc09a1. The updated host results supersede the earlier run for this review.

## Startup and verification update

Baseline reviewed in `origin/main` for issue #10 — SRS and SWA v0.5, SCD and VVP v0.6.

**SR-11 / SWR-07 / DM-05.** SWM-10 runs the power-on self-test. It calls SWM-05 for memory checks and SWM-06 for output and lamp checks. The watchdog and supply monitor must also pass. SWM-10 keeps `enabled` false while any check is pending or failed. SWM-03 clears the vote count on every disabled tick. Both simulated requests remain off until three fresh qualifying ticks after enable.

**TC-13.** The host test holds enable low for 25 simulated ticks with both votes positive, releases it for three ticks and then removes permission again. The duration is a test stimulus. The combined host suite also checks a missing watchdog reset and a failed supply check. The host model cannot exercise the hardware or verify SCD §7.8 timing. A-08 is closed upstream.

## TC-25 verification evidence

Run `python tests/run_tests.py` from this folder with Python 3, Git and LLVM-MinGW 20.1.7 on PATH. The runner extracts only Role 7 at commit ddc09a1 into a temporary directory, builds the three test programs and regenerates [results](tests/results/results.txt) and [coverage](tests/results/coverage.txt). No local Role 7 checkout changes are required.

| Role 6 host metric | Covered | Method |
|---|---:|---|
| Executable statements | 63/63 | Reviewed statement map checked against execution counts and guarded bodies |
| Branch outcomes | 98/98 | LLVM source-based coverage |
| MC/DC conditions | 30/30 | LLVM MC/DC, including all four SWM-03 vote conditions |
| Regions | 116/116 | LLVM source-based coverage |

The measured files are Inputs.h, Role6Output.cpp and DueInputs.h. The ADC uses a host stub. LLVM includes the single-line memory injection hook in region and line counts. The statement map excludes that hook, counts each if and its body separately, and must be reviewed after edits. LLVM warnings for unsupported nested expressions in test assertions do not affect the measured Role 6 decisions.

The isolated vote test starts with enabled, consistent inputs and both votes true. Each of four cases changes one argument and expects rejection. Sensor-level disagreement couples the two votes, so these independent pairs apply to the decision function. They do not prove every combination is reachable from sensor readings.

The combined test feeds one paired sample stream to two Role 7 OutApp instances on a shared FakeHal circuit. It covers normal startup, baby seat, invalid seat, memory corruption, missing samples, missing watchdog reset and invalid supply. It does not exercise independent board clocks, a physical link or real ADC timing. See [integration.cpp](tests/integration.cpp).

## Module tests

Run from this folder with a C++11 compiler. This runs the unit subset of [results.txt](tests/results/results.txt).

```sh
g++ -std=c++11 -Wall -Wextra -Werror -Ifirmware/AirbagECU_In tests/tests.cpp -o role6.exe
./role6.exe
```

Keep tests.cpp out of the Arduino sketch. Include DueInputs.h and Inputs.h.
Call beginInputs() in setup(), then readA() on Due 1 or readB() on Due 2.
The host model calls step(state, sample, enabled) once per simulated millisecond.
Keep one State across ticks. Use fresh paired samples. Requests are levels.
The example thresholds are for simulated inputs only.

## SWM-01 to SWM-05

```mermaid
flowchart TD
    M{SWM-05 state intact?} -->|No| F[Memory fault and both requests off]
    M -->|Yes| R{SWM-01 in range?}
    R -->|No| X[Flag fault and reset count]
    R -->|Yes| P{SWM-02 plausible?}
    P -->|No| X
    P -->|Yes| V{SWM-03 enabled with two positive votes?}
    V -->|No| Z[Reset count]
    V -->|Yes| C[Increment up to three]
    C --> S[SWM-04 update seat timer]
    X --> S
    Z --> S
    S --> D{Three votes in succession?}
    D -->|No| O[Both off]
    D -->|Yes| B{Both report no baby seat for 20 ms?}
    B -->|Yes| A[Both requested]
    B -->|No| L[Driver only]
    O --> T[Save state and complement]
    A --> T
    L --> T
```

## Role 7 interface review — SWD-OUT v0.6 (ddc09a1)

All 18 host groups passed, including seven combined scenarios. The interface build used the exact afs_types.h from ddc09a1. See [results.txt](tests/results/results.txt). Build against the Role 7 header from the same revision. For a checkout with the v0.6 layout at ddc09a1, run from this directory:

```sh
g++ -std=c++11 -Wall -Wextra -Werror -DROLE6_HOST_TEST -I ../07_software_outputs/07_software_outputs/firmware/AirbagECU_Out -Ifirmware/AirbagECU_In firmware/AirbagECU_In/Role6Output.cpp tests/interface_test.cpp -o interface_test.exe
./interface_test.exe
```

Keep all tests and the tests directory outside the Arduino sketch. In the single-threaded host loop, call `role6Submit(pair, enabled, linkOk)` once immediately before `role6GetOutput(&o)` each tick. The adapter translates SWI-03 seat codes, SWI-04 command bits and inverse, and SWI-07 fault flags using afs_types.h. A missing pair inhibits requests, reports cross-link loss and breaks the qualification timers. The sketch still needs a synchronized sample source and mode permission from SWM-10.

### SWD-OUT v0.6 section 7.2

The host scenario uses the same 2500 ms startup interval as Role 7 after reset. Call role6Reset() at simulated boot and again after the simulated watchdog reset at 10 ms. The first valid paired tick checks the SWM-05 state word against its inverse before processing inputs. A mismatch persists on bit 3 and blocks both requests. This checks only the retained model state. Full target memory diagnostics and the <5 ms step limit require board verification.

During initial qualification, matching valid readings send state 1 with bit 2 clear. At 20 ms, stable no-seat sends 0 and baby seat sends 1. Invalid or conflicting readings still send 2 with bit 2 set. Later seat changes report invalid during debounce. Role 7 handles short transitions as described under F-02. State 1 during startup means suppression, not confirmed occupancy.

SR-07 allocates 8 ms to Role 6 and 2 ms to Role 7. Host tests observe the first request on qualifying tick 3 at a simulated 1 ms cadence. Measure acquisition, link delay, scheduling and execution on both boards. Check end-to-end latency and the separate channel A decision skew limit of 10 ms. Two v0.6 OutApp instances confirmed the request on tick 4 in the synchronized host scenario.

Never define ROLE6_HOST_TEST in a board build.
