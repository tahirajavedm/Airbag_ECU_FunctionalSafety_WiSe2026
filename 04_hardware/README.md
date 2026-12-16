# 4 Hardware and realization

**Deliverables:** Architecture diagram, sensors, controller, outputs, ranges, redundancy, hardware watchdog, data sheets, realization concept, failure rates per component

**Dependencies:** Waits for: SRS and safety concept from 3.

**Owner:** Chris Rohan Yeeda

**Status:** Final, v0.8 (2026-12-16). HWD_Airbag_ECU_v0.8.docx and block diagram v0.7. Aligned to SRS v0.6, SCD v0.7, SWA v0.6, VVP v0.7 and CALC v0.2. A-08 closed with role 7. Role 4 review of CALC 7.3 and 7.6 in issue #12. All deliverables covered.

**Rules**
- Use the common Word template (folder 01_management/template).
- Name files `[DocID]_[Title]_v[version].docx`, for example `HARA_Airbag_ECU_v0.1.docx`.
- Label items with IDs (SG-01, SR-01, TC-01).

**Data sheets**

| Part | Used for | Data sheet |
|---|---|---|
| Arduino Due (SAM3X8E) | Controller channel A, B | [Arduino Due](https://docs.arduino.cc/hardware/due/) |
| ADXL1005 | Acceleration sensor 1 | [ADXL1005](https://www.analog.com/en/products/adxl1005.html) |
| ADXL1002 | Acceleration sensor 2 | [ADXL1002](https://www.analog.com/en/products/adxl1002.html) |
| ADXRS652 | Gyroscope | [ADXRS652](https://www.analog.com/en/products/adxrs652.html) |
| MPXHZ6115A | Pressure sensor | [MPXHZ6115A](https://www.nxp.com/docs/en/data-sheet/MPXHZ6115A.pdf) |
| TPS3430 | Window watchdog | [TPS3430](https://www.ti.com/lit/ds/symlink/tps3430.pdf) |
| TPS3809K33 | Supply monitor | [TPS3809](https://www.ti.com/lit/ds/symlink/tps3809.pdf) |
| SN65HVD230 | CAN transceiver | [SN65HVD230](https://www.ti.com/lit/ds/symlink/sn65hvd230.pdf) |
| LM4040 | Voltage reference | [LM4040](https://www.ti.com/lit/ds/symlink/lm4040.pdf) |
| BC337 / BC327 | Firing switches | [BC337](https://www.onsemi.com/pdf/datasheet/bc337-d.pdf), [BC327](https://www.onsemi.com/pdf/datasheet/bc327-d.pdf) |
