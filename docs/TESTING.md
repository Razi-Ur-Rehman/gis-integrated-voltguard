# VoltGuard – Testing Documentation

## 1. Approach

* **Harness**: a small self-registering assertion framework in `tests/TestFramework.h`
  (`TEST_CASE`, `CHECK`, `CHECK_EQ`, `CHECK_NEAR`, `CHECK_THROWS`, `CHECK_NOTHROW`). A failed
  check is recorded and the test continues, so one run lists every broken expectation.
  The executable's exit code is the number of failed test cases.
* **Unit tests** (`tests/unit/`, 51 cases) test each class on its own with small inputs
  whose expected results were calculated by hand.
* **Integration tests** (`tests/integration/`, 10 cases) run the whole workflow from the CSV
  files to the exported `GeneratedSchedule.csv`, including the interactive CLI driven by
  scripted input.
* **Fixtures** (`tests/fixtures/`): `invalid/` holds deliberately broken CSV files for the
  validation rules; `missing_column/` holds a file without a required column.
* Integration tests copy the sample data into `build/test_output/sample_copy/` so that
  test exports never overwrite `data/GeneratedSchedule.csv`.
* `gis/scripts/check_zone_risk.py` recomputes the prediction formulas in Python as an
  independent cross-check of the C++ numbers.

## 2. How to run

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure      # or run build/unit_tests and build/integration_tests
```

## 3. Unit test cases

| # | File | Test case | What is verified |
|---|---|---|---|
| U1 | test_core | TimeSlot parses and formats clock times | `HH:MM` parsing, `24:00`, rejection of `24:15`, `9am`, `10:7`, `12:60` |
| U2 | test_core | Day is divided into 96 slots of 15 minutes | 96 slots, duration rounding up, zero duration rejected |
| U3 | test_core | covering rounds outward, within rounds inward | 09:10–09:50 → 09:00–10:00 (records) / 09:15–09:45 (windows); 23:59 = 24:00 |
| U4 | test_core | TimeSlot overlap, containment and operators | half-open overlap, `operator==`, `operator<`, invalid ranges |
| U5 | test_core | Date parsing, validation and day differences | leap years, `operator-`, invalid dates |
| U6 | test_core | String helpers parse strictly | strict int parse, BOM trimming |
| U7 | test_models | ApplianceFactory creates the right subclass | factory + virtual dispatch through base reference |
| U8 | test_models | Appliance enforces its invariants | non-positive watts/duration/priority, window too short, empty id |
| U9 | test_models | Appliance candidate blocks and energy | all start positions inside the window, Wh |
| U10 | test_models | operator< ordering | priority, then wattage, then id |
| U11 | test_models | UPS prefers to finish right before the next outage | `UPSUnit::placementPenalty` override |
| U12 | test_models | HouseholdProfile owns appliances | duplicate id rejected, deep copy via `clone()`, load limit validation |
| U13 | test_models | FeederPattern expands a recurring outage | 60 min every 240 min from 09:00 → 6 intervals |
| U14 | test_models | Schedule tracks per-slot load | load timeline, duplicate block rejected, removal |
| U15 | test_prediction | Historical Frequency formula | 3 of 4 days → 75 %, 1 of 4 → 25 %, risk bands |
| U16 | test_prediction | Missing days excluded | 1 outage day + 1 no-outage day, 1 missing → 50 % (not 33 %) |
| U17 | test_prediction | Overlapping records count once | union per day |
| U18 | test_prediction | Weighted Adaptive formula | outages on days 6,7 → 13/28 = 46.43 %; days 1,2 → 3/28 = 10.71 %; frequency model gives 28.57 % for both |
| U19 | test_prediction | Weighted window and missing days | days older than 7 ignored; missing day excluded → 5/12 |
| U20 | test_prediction | Fixed Feeder | pattern intervals 100 %, others 0 % |
| U21 | test_prediction | Data checks | no records → `InsufficientDataException`; other zone's record → `ValidationException` |
| U22 | test_prediction | RiskProfile windows, exposure, categories | window merging, peak, exposure = 0.8 risk-hours, thresholds 30/70 |
| U23 | test_prediction | PredictionModelFactory | name parsing, each kind created |
| U24 | test_spatial | Records are filtered by zoneId | only the selected zone's records returned |
| U25 | test_spatial | Unknown zone | `ZoneNotFoundException` |
| U26 | test_spatial | Same model, different zones | zone A 09:00 = 100 %, zone B 09:00 = 0 %, zone B 20:00 = 50 % |
| U27 | test_spatial | Zone with no records | historical models fail clearly; Fixed Feeder still works |
| U28 | test_spatial | Zone summaries | record counts, days, average hours, busiest hour |
| U29 | test_constraints | Wattage ceiling | 1000 W + 1800 W = 2800 W > 2500 W rejected; `WattageOverloadException`; touching blocks allowed |
| U30 | test_constraints | Window and duration | outside window and wrong duration rejected |
| U31 | test_constraints | Overlapping assignment | same appliance cannot overlap itself |
| U32 | test_constraints | Audit | invalid schedule and 4 overloaded quarter-hours detected |
| U33 | test_constraints | Diagnosis | "exceeds" reason when an appliance alone is above the ceiling |
| U34 | test_strategies | Every strategy avoids a high-risk window | soft constraint honoured when a safe slot exists |
| U35 | test_strategies | Unavoidable risky slot is used and flagged | `Scheduled (Risk Warning)` + WARNING explanation |
| U36 | test_strategies | Priority-First earliest slot | 06:00–07:00 |
| U37 | test_strategies | Higher priority wins | P1 placed, P3 unscheduled with reason |
| U38 | test_strategies | Peak-Load-Balancing spreads | 3 × 1000 W: PF peak 3000 W, PLB peak 1000 W |
| U39 | test_strategies | Minimize-Disruption | picks lower-exposure slot than PF |
| U40 | test_strategies | UPS charging before outage | 12:00–14:00 for an outage at 14:00, all strategies |
| U41 | test_strategies | Conflict resolver | moves A to 08:00 so fixed-window B fits at 07:00; audit passes |
| U42 | test_strategies | Appliance above ceiling | reported unscheduled, nothing placed |
| U43 | test_strategies | Comparator | 3 rows, PLB peak ≤ PF peak |
| U44 | test_strategies | StrategyFactory | name parsing |
| U45 | test_data | CsvTable | quotes, escaped quotes, comments, CRLF, line numbers, unterminated quote |
| U46 | test_data | Missing file / missing column | `FileIOException`, `FileFormatException` |
| U47 | test_data | Invalid appliance rows | duplicate id, missing name, 0 W, negative duration, bad time, window too short, unknown category, non-numeric watts → 8 errors, 2 rounding warnings, 3 valid |
| U48 | test_data | Zone validation | duplicate and blank zone ids |
| U49 | test_data | Outage validation | missing zoneId, unknown zoneId, impossible date, end before start, half `NONE`, bad time, zone without records warning |
| U50 | test_data | loadAll | missing files collected into the report instead of thrown |
| U51 | test_data | Schedule export | CSV columns and quoting round-trip |

## 4. Integration test cases

| # | Test case | What is verified |
|---|---|---|
| I1 | Sample data loads without validation errors | 4 zones, 8 appliances, 0 errors, ≥ 20 observed days per zone |
| I2 | All 3 models × 3 strategies × 4 zones | 36 complete runs: audit passes, peak ≤ ceiling, ≥ 6 tasks scheduled, exported CSV re-read with correct ZoneId / model / strategy columns |
| I3 | Predictions and schedules reflect the selected zone | zone A vs B differ in > 10 intervals; A morning high risk, B evening high risk; at least one appliance moves; Fixed Feeder identical for both zones |
| I4 | Weighted model reacts to recent change | zone A 20:15 weighted risk exceeds historical by > 30 points |
| I5 | Comparison | 3 strategies, all within ceiling, 8 tasks accounted for |
| I6 | Engine zone errors | no zone selected, unknown zone, invalid load limit |
| I7 | Invalid input files | bad rows excluded, valid rows still scheduled; zone without records handled |
| I8 | Interactive CLI | proposal zone menu text, schedule, export, comparison, model change, zone summary, exit |
| I9 | CLI input robustness | invalid menu input re-prompted; end of input exits cleanly |
| I10 | Batch mode | command-line run for zone C exports 8 rows; bad options rejected |

## 5. Results

Last full run (all 61 test cases):

```
Running 51 VoltGuard test case(s)
  ...
ALL TESTS PASSED: 51/51 test cases passed

Running 10 VoltGuard test case(s)
  [PASS] Sample data loads without validation errors
  [PASS] All 3 models x 3 strategies x 4 zones: valid plan and exported CSV
  [PASS] Predictions and schedules reflect the selected zone
  [PASS] Weighted model reacts to Zone A's recent evening outages
  [PASS] Comparison reports all strategies for the selected zone
  [PASS] Engine reports zone errors clearly
  [PASS] Invalid input files: bad rows are excluded, the rest still schedules
  [PASS] Interactive CLI: zone menu, schedule generation, export, exit
  [PASS] Interactive CLI rejects invalid menu input and survives end of input
  [PASS] Batch mode runs one plan and exports it
ALL TESTS PASSED: 10/10 test cases passed
```

Replace this section with your own run output (and screenshots) for the final report.
