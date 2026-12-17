# Airbag ECU: Functional Safety Portfolio

Hochschule Harz, Functional Safety, WiSe 2026. Lecturer: J. Fochtmann.

## Project
Airbag Electronic Control Unit (ECU). Safety analysis, requirements, architecture, calculations, software and tests.

## Team
| Topic | Role | Member | GitHub username |
|---|---|---|---|
| 1 | Management and safety plan | Tahira Javed | tahirajavedm |
| 2 | Hazard analysis | Janakshi Madulika Kumarage | madulikajanakshi1998-cmd |
| 3 | Requirements, V&V plan, top-level software architecture | Vibha Hande | vibha-hande |
| 4 | Hardware and realization | Chris Rohan Yeeda | RohanYeeda |
| 5 | Calculations and architecture verification | Apeksha Motade | apeksham1810 |
| 6 | Software: inputs and logic | Shivani Dimri | Shivu2707 |
| 7 | Software: outputs, CAN and modes | Sakshi Chatane | Sakshi-Chatane |
| 8 | Testing | Karthik Kishor | karthikkishor1264 |

## Folders
| Folder | Content |
|---|---|
| 01_management | Safety plan, template, trace matrix, document list, minutes |
| 02_hazard_analysis | HARA, SIL/ASIL, safety goals |
| 03_requirements | SRS, safety concept and safe states, V&V plan, software architecture |
| 04_hardware | Architecture, components, data sheets, realization concept |
| 05_calculations | SFF, DC, PFD, PFH, common cause, SIL verification |
| 06_software_inputs | Code and design for inputs and logic |
| 07_software_outputs | Code and design for outputs, CAN and modes |
| 08_testing | Test cases, test files, outputs, reports |
| 09_presentation | Common slide deck |

## ID rules
| Prefix | Meaning |
|---|---|
| H- | Hazard |
| SG- | Safety goal |
| SR- | Safety requirement |
| HR- | Hardware requirement |
| SWR- | Software requirement |
| TC- | Test case |

Example chain: H-01, SG-01, SR-01, SWR-01, TC-01.

## Working rules
1. Each member works in the own folder.
2. Every document uses the common template.
3. Every change gets a short commit message, for example `HARA v0.2: added baby seat case`.
4. Open points go into a GitHub Issue.
5. Version numbers: 0.x for drafts, 1.0 for released.
