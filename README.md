# VoltGuard: GIS-Integrated Smart Load-Shedding & Appliance Schedule Optimizer

CS-212 Object-Oriented Programming – Complex Engineering Problem, Group 04
(Razi Ur Rehman, Faizan Ali, Muqaddas Noor), IGIS, NUST.

VoltGuard is a C++17 command-line application. It reads historical outage records that
were assigned to geographical zones in QGIS, estimates the outage risk of each 15-minute
interval for the household's zone, and builds a daily appliance schedule that respects the
household wattage ceiling, each appliance's window, duration and priority. Predicted
outages are avoided where a feasible alternative exists.

> The bundled outage data and zone boundaries are **synthetic and illustrative**. They are
> not real utility records, and the risk values must not be read as real predictions.

## Features (proposal section D)

| Proposal | Implementation |
|---|---|
| D.1 Three prediction models | `FixedFeederModel`, `HistoricalFrequencyModel`, `WeightedAdaptiveModel` behind `PredictionModel` |
| D.2 Appliance categories | `ShiftableAppliance`, `TimeBoundAppliance`, `UPSUnit` behind `Appliance` |
| D.3 Three strategies | `PriorityFirstStrategy`, `PeakLoadBalancingStrategy`, `MinimizeDisruptionStrategy` behind `ScheduleStrategy` |
| D.4 Conflict resolution | 96 × 15-min slots, `ConstraintChecker` (hard constraints), outage risk as soft preference with warnings, `ConflictResolver` repair pass, unscheduled tasks with reasons |
| D.5 Visualization | schedule table with explanations, predicted windows, 24-hour ASCII timeline, zone shown on every plan, zone selection menu |
| D.6 CSV persistence | `Appliances.csv`, `Outages.csv`, `ZoneProfiles.csv` in; `GeneratedSchedule.csv` out |
| D.7 Strategy comparison | tasks scheduled, peak load and outage-risk exposure for all three strategies |
| D.8 Validation | missing fields, duplicate ids, non-positive values, bad times/dates, windows too short, unknown or missing zone ids; bad rows reported and excluded |
| D.9 QGIS preprocessing | `gis/` folder: zone polygons, outage points, PyQGIS spatial-join + map script, plain-Python equivalent |
| D.10 Zone-specific analysis | `ZoneProfile`, `OutageRecord::zoneId`, `SpatialRiskAnalyzer` |
| G.1 Three layers | `presentation/`, business (`models/`, `prediction/`, `spatial/`, `scheduling/`), `data/` |
| G.3 Testing | 51 unit + 10 integration test cases (`tests/`) |

## Project structure

```text
VoltGuard/
├── CMakeLists.txt
├── include/voltguard/
│   ├── core/          TimeSlot, Date, Exceptions, StringUtils
│   ├── models/        Appliance (+3 subclasses, factory), HouseholdProfile, FeederPattern,
│   │                  ZoneProfile, OutageRecord, RiskProfile, Schedule
│   ├── prediction/    PredictionModel (+3 models, factory)
│   ├── spatial/       SpatialRiskAnalyzer
│   ├── scheduling/    ScheduleStrategy, Strategies (+factory), ConstraintChecker,
│   │                  ConflictResolver, ScheduleComparator, SchedulerEngine
│   ├── data/          CSVHandler, DataValidator, CsvTable, ValidationReport
│   └── presentation/  VoltGuardCLI, ScheduleRenderer, ConsoleInput, AppOptions
├── src/               implementation files, same layout, plus main.cpp
├── data/              Appliances.csv, Outages.csv, ZoneProfiles.csv, GeneratedSchedule.csv
├── gis/               QGIS workflow, synthetic GIS data, PyQGIS and Python scripts, map preview
├── tests/             TestFramework.h, unit/, integration/, fixtures/
└── docs/              DESIGN.md (UML, layers, access control), TESTING.md
```

## Build

Requirements: a C++17 compiler (GCC 8+, Clang 7+, MSVC 2019+) and CMake 3.15+.

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Without CMake (from the `VoltGuard` folder):

```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/main.cpp src/core/*.cpp src/models/*.cpp \
    src/prediction/*.cpp src/spatial/*.cpp src/scheduling/*.cpp src/data/*.cpp \
    src/presentation/*.cpp -o voltguard
```

In Visual Studio 2019+ use *File > Open > Folder* on `VoltGuard/`; it reads `CMakeLists.txt`.

### Windows Smart App Control

If Windows reports "An Application Control policy has blocked this file" when you start
`voltguard.exe`, Smart App Control is blocking unsigned programs you compiled yourself. It
blocks every newly built executable, not just this project. Either build and run on a
machine (or lab PC) where Smart App Control is off, or switch it off under
*Windows Security > App & browser control > Smart App Control*. Note that Windows does not
let you switch it back on without resetting Windows.

## Run

Interactive menu (the program searches `./data`, `../data`, `../../data`):

```bash
./build/voltguard
```

```text
Welcome to VoltGuard!
Select Your Geographical Zone:
1. Zone A - Residential Area 1
2. Zone B - Residential Area 2
3. Zone C - Commercial Area
4. Zone D - Mixed-Use Area
Enter your choice:
```

Main menu: generate schedule (auto-exports `GeneratedSchedule.csv`), compare strategies,
change zone, choose prediction model, choose strategy, household settings (load limit,
fixed feeder pattern), zone outage summary, appliance list, validation report, reload data.

Batch mode (one run, useful for demos and screenshots):

```bash
./build/voltguard --zone A --model weighted --strategy disruption --compare
./build/voltguard --zone B --model historical --strategy priority --max-load 1500
./build/voltguard --zone C --model fixed --feeder 09:00,60,240
./build/voltguard --list-zones
./build/voltguard --help
```

Example (Zone A, weighted model, Minimize-Disruption):

```text
[!] Predicted Outage-Risk Windows for Zone A (risk >= 30%):
    - 08:00 - 09:00  (High risk: peak 100%, average 94%)
    - 14:00 - 16:00  (Moderate risk: peak 57%, average 57%)
    - 20:00 - 21:15  (High risk: peak 100%, average 82%)

Time Window   | Appliance        | Type       | Load   | Status
05:00 - 05:45 | Electric Geyser  | Shiftable  | 1500 W | Scheduled
06:00 - 07:00 | Water Pump       | Shiftable  | 1000 W | Scheduled
07:00 - 07:15 | Microwave        | Time-Bound | 1200 W | Scheduled
09:15 - 10:15 | Washing Machine  | Shiftable  |  600 W | Scheduled
...
18:00 - 20:00 | UPS Charger      | Backup     |  400 W | Scheduled
              |   -> ...; Charged on grid power before the high-risk outage interval at 20:00; ...
```

## Dashboard

A web dashboard runs the C++ program with the options you pick and draws the results (plan timeline, load profile, risk windows, strategy comparison, zone map, validation report, raw engine output):

```bash
node dashboard/server.js     # then open http://localhost:8080
```

See `dashboard/README.md`. Node.js 18+ is needed; the Codespaces dev container installs it.

## Data files

| File | Columns |
|---|---|
| `Appliances.csv` | `Id,Name,Category,PowerWatts,DurationMinutes,Priority,EarliestStart,LatestEnd` |
| `Outages.csv` | `Date,StartTime,EndTime,ZoneId` (`NONE,NONE` = observed day without outage) |
| `ZoneProfiles.csv` | `ZoneId,ZoneName` |
| `GeneratedSchedule.csv` | written by the program; one row per appliance with status and explanation |

Regenerate the GIS-derived files with `python gis/scripts/spatial_join_export.py` or with
QGIS (see `gis/QGIS_WORKFLOW.md`).

## Documentation

* `docs/DESIGN.md` – Stage 2 design: layers, data flow, UML class and sequence diagrams,
  relationships, access control, algorithms.
* `docs/TESTING.md` – test plan, every test case, results.
* `gis/QGIS_WORKFLOW.md` – QGIS steps, zone description, thematic map.

## Scope and limitations

Offline CLI, local CSV files, one 24-hour plan at 15-minute resolution, 3–5 predefined
zones selected manually, rule-based greedy heuristics (no global optimum guaranteed), no
machine learning, no live utility data, no appliance control. Predicted windows are
estimates, not utility schedules. See proposal section J.
