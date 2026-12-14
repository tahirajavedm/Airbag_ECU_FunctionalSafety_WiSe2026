
## Coverage gaps and reasons (VVP v0.6 7.3)

Target: 100 % statement and 100 % branch coverage of the safety-related code. Statement coverage is 100 %. The branches below are not reached. Each one is a defensive guard that the design makes unreachable with the current constants. They stay in the code as defence in depth.

| File, line | Condition (branch not taken) | Reason |
|---|---|---|
| out_app.cpp, STARTUP to ARMED condition (2 branches) | `m_wdTest == WDT_DONE` or `m_supplyTested` still false at 2500 ms | The watchdog test ends after at most 20 ms (reset or fault). The supply test runs at 40 ms. Both are done long before 2500 ms. The guard keeps the order safe if the times are changed. |
| out_app.cpp, same condition (2 branches) | Channel B with an HS test not done at 2500 ms | The HS tests run at 20 ms and 30 ms. Same reason as above. |
| out_app.cpp, fire confirmation counter | `m_confirmCnt < 0xFF` false (counter full) | At 2 equal commands the mode changes to CRASH, so the counter never passes 2. Saturation guard against overflow. |
| watchdog_handler.cpp, service condition | 5th cycle reached but less than 3 ms since the last service | With a 1 ms cycle 5 cycles take at least 4 ms. The guard keeps the service out of the closed window (2.22 ms) if the cycle time is ever shortened. |
