# 5 Calculations and architecture verification

**Deliverables:** Failure rates, SFF, DC, PFD, PFH, common cause, SIL verification, architecture verification

**Dependencies:** Waits for: 2 and 4.

**Owner:** Apeksha Motade

**Status:** Draft v0.1, based on HARA v0.5, SRS/SCD/VVP v0.4 and HWD v0.7. All deliverables covered. Review by role 4 in issue #12.

**Files**

| File | Content |
|---|---|
| CALC_Airbag_ECU_v0.1.docx | FMEDA SG-01 to SG-05, SFF, DC, PFD, PFH, common cause, Route 1H, ISO 26262 metrics, sensitivity, TC-26 |
| CALC_Airbag_ECU_model_v0.1.py | Calculation model. Run `python3 CALC_Airbag_ECU_model_v0.1.py` to print all values. Flag A05 = assumption A-08 |

**Results (values for SCD 7.8)**

| SG | SIL | Mode | Target | Calculated | Route 1H |
|---|---|---|---|---|---|
| SG-01 | 3 | PFH | < 1E-07 /h | 1.6E-09 /h | SIL 3 |
| SG-02 | 2 | PFD | < 1E-02 | 4.5E-04 | SIL 1 (one baby-seat switch) |
| SG-03 | 2 | PFD | < 1E-02 | 4.2E-03 | SIL 2 |
| SG-04 | 1 | PFD | < 1E-01 | 4.2E-03 | SIL 2 |
| SG-05 | 2 | PFH | < 1E-06 /h | 1.6E-09 /h | SIL 3 |

**Rules**
- Use the common Word template (folder 01_management/template).
- Name files `[DocID]_[Title]_v[version].docx`, for example `HARA_Airbag_ECU_v0.1.docx`.
- Label items with IDs (SG-01, SR-01, TC-01).
