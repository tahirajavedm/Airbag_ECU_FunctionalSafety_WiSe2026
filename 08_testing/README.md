# 8 Testing

**Deliverables:** Sensor range tests, integration and system tests, code coverage, test reports, demo

**Dependencies:** Waits for: 4, 6 and 7. Test cases come from the V&V plan of 3.

**Owner:** Karthik Kishor

**Status:** TST v0.3 (2026-12-16), all tests repeated on SWD-OUT v0.6 and CALC v0.2. Host tests are the final result (group decision 2026-12-10). Board tests optional.

**Rules**
- Use the common Word template (folder 01_management/template).
- Name files `[DocID]_[Title]_v[version].docx`, for example `HARA_Airbag_ECU_v0.1.docx`.
- Label items with IDs (SG-01, SR-01, TC-01).

## Content
| Path | Content |
|---|---|
| `TST_Airbag_ECU_v0.3.docx` | Test report TC-01 to TC-26, time limits, coverage, findings F-01 to F-04 |
| `Role8_trace_rows.xlsx` | Rows for the trace matrix and the document list (role 1 copies them in) |
| `tests/system_test.cpp` | Integration and system tests TC-01 to TC-24 (host model) |
| `tests/run_tests.sh` | Runs the system tests and the module tests of roles 6 and 7 with coverage |
| `tests/results/` | Results, coverage, console output |
| `tests/results/evidence/` | One evidence file per test case, for example `TC-08_host.txt` |

## Results (host model, SW 0x05)
| Item | Result |
|---|---|
| System and integration tests TC-01 to TC-24 | 24 of 24 passed |
| Role 6 module tests (regression) | 18 of 18 groups passed |
| Role 7 module tests (regression) | 50 of 50 passed |
| Coverage role 6 | Statements, branches, MC/DC 100 % |
| Coverage role 7 | Lines 100 %, branches 98.4 % (6 gaps accepted) |
| TC-26 (CALC review) | Values confirmed. SG-02 Route 1H SIL 1 open |

## Test model
The real code of role 6 feeds two Role 7 OutApp instances (channel A and B) on the shared FakeHal circuit of role 7 (HWD 7.6). One cycle = 1 ms. A PC main ECU checks the crash frames with `a05CrashEvent()` (rule A-08). Faults are injected on sensor values, seat line, switches, read-back, CAN and the Role 6 command.

## Run
Needs g++, gcovr (`pip install gcovr`) and clang/llvm 18 or newer with the profile runtime.
```
cd 08_testing/tests
./run_tests.sh
```

## Board tests (optional)
Optional (group decision 2026-12-10). TST 7.9 lists them. Evidence files from the board: `TC-xx_serial.txt`.

## Demo
Start-up with lamp test. Then serial commands of role 7 (115200 baud): `a` crash (both LEDs), `b` baby seat (driver only), `r` sensor fault (lamp on), `s` status.
