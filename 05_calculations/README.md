# 5 Calculations and architecture verification

**Deliverables:** Failure rates, SFF, DC, PFD, PFH, common cause, SIL verification, architecture verification

**Dependencies:** Waits for: 2 and 4.

**Owner:** Apeksha Motade

**Status:** v0.2 (2026-12-16). Review comments of issue #12 answered: power-on test of SR-11 (LFM SG-01 95.7 %), A-08 confirmed, gyroscope and pressure sensor counted for SG-03 (SWI6 7.6). Based on HARA v0.5, SRS v0.5, SCD v0.6, VVP v0.6, HWD v0.7, TST v0.2. TC-26: pass, open point SG-02 (OP-03, role 2).

**Files**

| File | Content |
|---|---|
| CALC_Airbag_ECU_v0.2.docx | FMEDA SG-01 to SG-05, SFF, DC, PFD, PFH, common cause, Route 1H, ISO 26262 metrics, sensitivity, TC-26 |
| CALC_Airbag_ECU_model_v0.2.py | Calculation model. Run `python3 CALC_Airbag_ECU_model_v0.2.py` to print all values |

**Results (values for SCD 7.8)**

| SG | SIL | Mode | Target | Calculated | Route 1H |
|---|---|---|---|---|---|
| SG-01 | 3 | PFH | < 1E-07 /h | 1.6E-09 /h | SIL 3 |
| SG-02 | 2 | PFD | < 1E-02 | 4.5E-04 | SIL 1 (one baby-seat switch) |
| SG-03 | 2 | PFD | < 1E-02 | 4.4E-03 | SIL 2 |
| SG-04 | 1 | PFD | < 1E-01 | 4.2E-03 | SIL 2 |
| SG-05 | 2 | PFH | < 1E-06 /h | 1.6E-09 /h | SIL 3 |

LFM of SG-01: 95.7 % (target 90 %), with the power-on test of SR-11.

**Rules**
- Use the common Word template (folder 01_management/template).
- Name files `[DocID]_[Title]_v[version].docx`, for example `HARA_Airbag_ECU_v0.1.docx`.
- Label items with IDs (SG-01, SR-01, TC-01).
