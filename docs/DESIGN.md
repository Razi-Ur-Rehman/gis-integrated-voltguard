# VoltGuard – System Design (Stage 2)

This document describes the classes, relationships, access control and data flow of
VoltGuard as implemented in this repository. Diagrams use Mermaid; they render on GitHub,
in VS Code (Markdown Preview Mermaid Support) and at <https://mermaid.live>. You can paste
them into draw.io (Arrange > Insert > Advanced > Mermaid) to produce images for the report.

## 1. Three-layer architecture

| Layer | Folder | Main classes | Proposal sections |
|---|---|---|---|
| Presentation | `presentation/` | `VoltGuardCLI`, `ScheduleRenderer`, `ConsoleInput`, `AppOptions` | D.5, D.7 |
| Business logic | `models/`, `prediction/`, `spatial/`, `scheduling/` | `Appliance` hierarchy, `HouseholdProfile`, `PredictionModel` hierarchy, `SpatialRiskAnalyzer`, `ScheduleStrategy` hierarchy, `ConstraintChecker`, `ConflictResolver`, `ScheduleComparator`, `SchedulerEngine` | D.1–D.4, D.7, D.10 |
| Data | `data/` | `CSVHandler`, `DataValidator`, `CsvTable`, `ValidationReport` | D.6, D.8 |
| Shared core | `core/` | `TimeSlot`, `Date`, exception hierarchy, string helpers | all |

Rules followed by the code:

* The presentation layer only talks to `SchedulerEngine`. It never opens a file.
* `SchedulerEngine` is the only business class that calls the data layer (`CSVHandler`).
* The data layer converts CSV rows into domain objects (`ZoneProfile`, `OutageRecord`,
  `Appliance`) and knows nothing about prediction or scheduling.
* QGIS preprocessing happens before the program runs (see `gis/QGIS_WORKFLOW.md`).

```mermaid
flowchart LR
    subgraph GIS["Outside the application (QGIS)"]
        Z[zone polygons] --> J[point-in-polygon<br/>spatial join]
        P[outage report points] --> J
        J --> CSV1[(Outages.csv)]
        J --> CSV2[(ZoneProfiles.csv)]
        J --> MAP[thematic map]
    end
    CSV3[(Appliances.csv)]
    subgraph DATA["Data layer"]
        H[CSVHandler] --> V[DataValidator]
    end
    subgraph BL["Business-logic layer"]
        E[SchedulerEngine] --> S[SpatialRiskAnalyzer]
        S --> M[PredictionModel]
        M --> R[RiskProfile]
        R --> ST[ScheduleStrategy]
        ST --> C[ConstraintChecker]
        ST --> CR[ConflictResolver]
        ST --> SC[Schedule]
    end
    subgraph UI["Presentation layer"]
        CLI[VoltGuardCLI] --> REN[ScheduleRenderer]
    end
    CSV1 & CSV2 & CSV3 --> H
    V --> E
    CLI <--> E
    E --> H
    H --> OUT[(GeneratedSchedule.csv)]
```

### Data flow of one "Generate daily schedule" request

1. Start-up: `SchedulerEngine::loadData()` calls `CSVHandler::loadAll()`. Every row passes
   through `DataValidator`; invalid rows are reported in a `ValidationReport` and excluded.
2. The user selects a zone. `SchedulerEngine::selectZone()` asks `SpatialRiskAnalyzer` to
   confirm the zone exists (otherwise `ZoneNotFoundException`).
3. `SpatialRiskAnalyzer::predictForZone()` filters the outage records by `zoneId` and
   passes only that zone's records to the selected `PredictionModel`.
4. The model returns a `RiskProfile` (96 risk percentages).
5. The selected `ScheduleStrategy::generate()` builds a `Schedule`, using
   `ConstraintChecker` for hard constraints and `ConflictResolver` for repairs.
6. `ConstraintChecker::audit()` re-checks the finished schedule.
7. `VoltGuardCLI` asks `ScheduleRenderer` to print the plan, then `SchedulerEngine`
   exports it through `CSVHandler::saveSchedule()`.

```mermaid
sequenceDiagram
    actor User
    participant CLI as VoltGuardCLI
    participant E as SchedulerEngine
    participant SRA as SpatialRiskAnalyzer
    participant PM as PredictionModel
    participant SS as ScheduleStrategy
    participant CC as ConstraintChecker
    participant CSV as CSVHandler
    User->>CLI: 1. Generate daily schedule
    CLI->>E: generatePlan()
    E->>SRA: predictForZone(zoneId, model)
    SRA->>SRA: recordsForZone(zoneId)
    SRA->>PM: predict(zone, zoneRecords)
    PM-->>SRA: RiskProfile
    SRA-->>E: RiskProfile
    E->>SS: generate(household, risk)
    loop each appliance (strategy order)
        SS->>CC: isFeasible(appliance, block, schedule)
        SS->>SS: scoreCandidate() and keep best
    end
    SS-->>E: Schedule
    E->>CC: audit(schedule, household)
    E-->>CLI: PlanResult
    CLI->>User: plan, timeline, explanations
    CLI->>E: exportSchedule(schedule)
    E->>CSV: saveSchedule()
```

## 2. UML class diagram

Notation: `+` public, `-` private, `#` protected; `*` after a method name marks an
abstract (pure virtual) method. Filled diamond = composition, hollow diamond =
aggregation, triangle = inheritance, dashed arrow = dependency.

```mermaid
classDiagram
    direction TB

    class Appliance {
        <<abstract>>
        -string id_
        -string name_
        -int powerWatts_
        -int durationMinutes_
        -int durationSlots_
        -int priority_
        -TimeSlot window_
        +Appliance(id, name, watts, minutes, priority, window)
        +id() string
        +powerWatts() int
        +durationSlots() int
        +priority() int
        +window() TimeSlot
        +candidateBlocks() vector~TimeSlot~
        +energyWh() double
        +category()* ApplianceCategory
        +categoryLabel()* string
        +riskSensitivity()* double
        +isGridDependent() bool
        +placementPenalty(block, risk) double
        +placementNote(block, risk)* string
        +clone()* unique_ptr~Appliance~
        +operator<(other) bool
    }
    class ShiftableAppliance {
        +riskSensitivity() 1.5
        +placementNote(block, risk) string
    }
    class TimeBoundAppliance {
        +riskSensitivity() 1.0
        +placementNote(block, risk) string
    }
    class UPSUnit {
        +riskSensitivity() 1.2
        +placementPenalty(block, risk) double
        +placementNote(block, risk) string
    }
    Appliance <|-- ShiftableAppliance
    Appliance <|-- TimeBoundAppliance
    Appliance <|-- UPSUnit

    class ApplianceFactory {
        +parseCategory(text)$ ApplianceCategory
        +create(category, ...)$ unique_ptr~Appliance~
    }
    ApplianceFactory ..> Appliance : creates

    class HouseholdProfile {
        -int maxLoadWatts_
        -FeederPattern feederPattern_
        -string zoneId_
        -vector~unique_ptr~Appliance~~ appliances_
        +addAppliance(unique_ptr~Appliance~)
        +findAppliance(id) Appliance*
        +appliances() vector~const Appliance*~
        +setMaxLoadWatts(watts)
        +setFeederPattern(pattern)
    }
    HouseholdProfile "1" *-- "0..*" Appliance : owns
    HouseholdProfile "1" *-- "1" FeederPattern

    class FeederPattern {
        -int anchorMinutes_
        -int outageMinutes_
        -int cycleMinutes_
        +intervals() vector~TimeSlot~
    }

    class ZoneProfile {
        -string zoneId_
        -string zoneName_
        +zoneId() string
        +zoneName() string
        +displayName() string
    }
    class OutageRecord {
        -Date date_
        -TimeSlot interval_
        -string zoneId_
        -bool noOutage_
        +startSlot() int
        +endSlot() int
        +zoneId() string
        +isNoOutageDay() bool
        +noOutageDay(date, zoneId)$ OutageRecord
    }

    class SpatialRiskAnalyzer {
        -vector~ZoneProfile~ zones_
        -vector~OutageRecord~ records_
        +zone(zoneId) ZoneProfile
        +recordsForZone(zoneId) vector~OutageRecord~
        +summaries() vector~ZoneSummary~
        +predictForZone(zoneId, model) RiskProfile
    }
    SpatialRiskAnalyzer "1" *-- "1..*" ZoneProfile
    SpatialRiskAnalyzer "1" *-- "0..*" OutageRecord
    SpatialRiskAnalyzer ..> PredictionModel : passes zone records

    class PredictionModel {
        <<abstract>>
        +predict(zone, zoneRecords) RiskProfile
        +kind()* ModelKind
        +name()* string
        +usesHistoricalRecords()* bool
        #buildDailyOccupancy(records)$ map
        #doPredict(zone, zoneRecords)* RiskProfile
    }
    class FixedFeederModel {
        -FeederPattern pattern_
        #doPredict(zone, records) RiskProfile
    }
    class HistoricalFrequencyModel {
        #doPredict(zone, records) RiskProfile
    }
    class WeightedAdaptiveModel {
        +kWindowDays = 7
        #doPredict(zone, records) RiskProfile
    }
    PredictionModel <|-- FixedFeederModel
    PredictionModel <|-- HistoricalFrequencyModel
    PredictionModel <|-- WeightedAdaptiveModel
    PredictionModel ..> RiskProfile : produces
    class PredictionModelFactory {
        +create(kind, pattern)$ unique_ptr~PredictionModel~
    }
    PredictionModelFactory ..> PredictionModel : creates

    class RiskProfile {
        -array~double,96~ risk_
        -string modelName_
        -string zoneId_
        -int daysAnalysed_
        +risk(slot) double
        +exposure(block) double
        +maxRisk(block) double
        +windows(threshold) vector~OutageWindow~
        +nextWindowStart(slot, threshold) int
    }

    class ScheduleStrategy {
        <<abstract>>
        +generate(household, risk) Schedule
        +bestPlacement(appliance, schedule, risk, checker) optional~TimeSlot~
        +makeScheduledBlock(...) ScheduleBlock
        +riskTier(block, risk)$ int
        +name()* string
        #orderAppliances(household) vector~const Appliance*~
        #scoreCandidate(appliance, block, schedule, risk)* CandidateScore
        #selectionReason()* string
    }
    class PriorityFirstStrategy
    class PeakLoadBalancingStrategy
    class MinimizeDisruptionStrategy
    ScheduleStrategy <|-- PriorityFirstStrategy
    ScheduleStrategy <|-- PeakLoadBalancingStrategy
    ScheduleStrategy <|-- MinimizeDisruptionStrategy
    class StrategyFactory {
        +create(kind)$ unique_ptr~ScheduleStrategy~
    }
    StrategyFactory ..> ScheduleStrategy : creates

    class ConstraintChecker {
        -int maxLoadWatts_
        +check(appliance, block, schedule) ConstraintResult
        +enforce(appliance, block, schedule)
        +diagnoseUnschedulable(appliance, schedule) string
        +audit(schedule, household) vector~string~
    }
    class ConflictResolver {
        +resolve(schedule, household, risk, strategy, checker) vector~string~
    }
    ScheduleStrategy ..> ConstraintChecker : uses
    ScheduleStrategy ..> ConflictResolver : uses
    ScheduleStrategy ..> Schedule : builds

    class Schedule {
        -string zoneId_
        -string strategyName_
        -int maxLoadWatts_
        -vector~ScheduleBlock~ blocks_
        -array~int,96~ load_
        +addBlock(block)
        +removeBlock(applianceId) bool
        +loadAt(slot) int
        +peakLoad() int
        +totalRiskExposure() double
    }
    class ScheduleBlock {
        +string applianceId
        +int powerWatts
        +optional~TimeSlot~ slot
        +ScheduleStatus status
        +double riskExposure
        +string explanation
    }
    Schedule "1" *-- "0..*" ScheduleBlock

    class ScheduleComparator {
        +compareAll(household, risk)$ vector~ComparisonRow~
    }
    ScheduleComparator ..> StrategyFactory

    class SchedulerEngine {
        -CSVHandler csv_
        -ValidationReport report_
        -SpatialRiskAnalyzer analyzer_
        -HouseholdProfile household_
        -unique_ptr~PredictionModel~ model_
        -unique_ptr~ScheduleStrategy~ strategy_
        -optional~string~ zoneId_
        +loadData() ValidationReport
        +selectZone(zoneId)
        +selectModel(kind)
        +selectStrategy(kind)
        +generatePlan() PlanResult
        +compareStrategies() vector~ComparisonRow~
        +exportSchedule(schedule, file) string
    }
    SchedulerEngine *-- SpatialRiskAnalyzer
    SchedulerEngine *-- HouseholdProfile
    SchedulerEngine *-- PredictionModel
    SchedulerEngine *-- ScheduleStrategy
    SchedulerEngine *-- CSVHandler
    SchedulerEngine ..> ScheduleComparator

    class CSVHandler {
        -string dataDirectory_
        +loadZoneProfiles(report) vector~ZoneProfile~
        +loadOutageRecords(zones, report) vector~OutageRecord~
        +loadAppliances(report) vector~unique_ptr~Appliance~~
        +loadAll() DataSet
        +saveSchedule(schedule, file) string
    }
    class DataValidator {
        -ValidationReport& report_
        +zoneFromRow(table, row, seen) optional~ZoneProfile~
        +outageFromRow(table, row, zoneIds) optional~OutageRecord~
        +applianceFromRow(table, row, seen) unique_ptr~Appliance~
    }
    class CsvTable {
        +readFile(path)$ CsvTable
        +parse(text, source)$ CsvTable
        +value(row, column) string
        +writeFile(path, header, rows)$
    }
    class ValidationReport {
        -vector~ValidationIssue~ issues_
        +addError(file, line, msg)
        +addWarning(file, line, msg)
        +errorCount() int
    }
    CSVHandler ..> CsvTable
    CSVHandler ..> DataValidator
    DataValidator o-- ValidationReport : reports into
    DataValidator ..> ApplianceFactory

    class VoltGuardCLI {
        -SchedulerEngine& engine_
        -ConsoleInput input_
        -ScheduleRenderer renderer_
        +run() int
    }
    class ScheduleRenderer {
        -ostream& out_
        +plan(plan, household)
        +timeline(schedule, risk)
        +comparison(rows, zone, risk)
    }
    class ConsoleInput {
        +readInt(prompt, min, max) int
        +confirm(prompt, default) bool
    }
    VoltGuardCLI o-- SchedulerEngine : uses
    VoltGuardCLI *-- ScheduleRenderer
    VoltGuardCLI *-- ConsoleInput
```

### Supporting value types (core)

```mermaid
classDiagram
    class TimeSlot {
        -int start_
        -int end_
        +parseClock(hhmm)$ int
        +coveringClock(start, end)$ TimeSlot
        +withinClock(start, end)$ TimeSlot
        +overlaps(other) bool
        +contains(other) bool
        +overlapLength(other) int
        +operator==(other) bool
        +operator<(other) bool
    }
    class Date {
        -int year_
        -int month_
        -int day_
        +parse(iso)$ Date
        +daysSinceEpoch() long
        +operator-(other) long
        +operator<(other) bool
    }
    class VoltGuardException
    VoltGuardException <|-- FileIOException
    VoltGuardException <|-- FileFormatException
    VoltGuardException <|-- InvalidTimeException
    VoltGuardException <|-- ValidationException
    VoltGuardException <|-- WattageOverloadException
    VoltGuardException <|-- ZoneNotFoundException
    VoltGuardException <|-- InsufficientDataException
    VoltGuardException <|-- ConfigurationException
    VoltGuardException <|-- InputClosedException
    std_runtime_error <|-- VoltGuardException
```

## 3. Relationships

| Relationship | Kind | Why |
|---|---|---|
| `HouseholdProfile` → `Appliance` | Composition (`vector<unique_ptr<Appliance>>`) | Appliances live and die with the household; copying the household deep-copies them through `clone()`. |
| `SchedulerEngine` → `PredictionModel`, `ScheduleStrategy` | Composition (`unique_ptr` to the abstract base) | The engine owns exactly one active model and strategy and swaps them at runtime. |
| `SchedulerEngine` → `SpatialRiskAnalyzer`, `HouseholdProfile`, `CSVHandler` | Composition (by value) | Owned state of the business façade. |
| `SpatialRiskAnalyzer` → `ZoneProfile`, `OutageRecord` | Composition (by value) | The analyzer holds the imported GIS data. |
| `Schedule` → `ScheduleBlock` | Composition | A block only exists inside a schedule. `ScheduleBlock` copies the appliance data it needs, so a schedule stays valid after the household changes. |
| `VoltGuardCLI` → `SchedulerEngine` | Aggregation (reference) | The CLI uses an engine created in `main()`; it does not own it. |
| `DataValidator` → `ValidationReport` | Aggregation (reference) | Several validators write into one report owned by `CSVHandler::loadAll()`. |
| `ScheduleStrategy` → `ConstraintChecker`, `ConflictResolver` | Dependency | Created per run; no state is kept between runs. |
| Factories → products | Dependency (Factory Method) | `ApplianceFactory`, `PredictionModelFactory`, `StrategyFactory` keep `new`/`make_unique` of concrete classes in one place. |

## 4. OOP principles in the code

| Principle | Where |
|---|---|
| Abstraction | Pure virtual interfaces `Appliance`, `PredictionModel`, `ScheduleStrategy`. Callers use only the base types. |
| Encapsulation | All data members are `private`. Constructors validate invariants (`Appliance` rejects non-positive watts, a window that cannot fit the duration; `HouseholdProfile` rejects duplicate ids and a bad load limit). Collections are exposed read-only (`appliances()` returns `const Appliance*`). |
| Inheritance | 3 appliance classes, 3 prediction models, 3 strategies, 9 exception classes. |
| Runtime polymorphism | `std::unique_ptr<PredictionModel>` / `<ScheduleStrategy>` in `SchedulerEngine`; virtual `riskSensitivity()`, `placementPenalty()`, `placementNote()`, `clone()` on appliances; `scoreCandidate()` / `orderAppliances()` in strategies. |
| Compile-time polymorphism | Operator overloading: `TimeSlot::operator==`, `operator<`; `Date::operator-`; `Appliance::operator<` (priority sort); `operator<<` for `TimeSlot`, `Date`, `Appliance`. Function overloading: `ApplianceFactory::create`, `Schedule::peakLoad`. |
| Template Method pattern | `PredictionModel::predict()` → `doPredict()`; `ScheduleStrategy::generate()` → `orderAppliances()` + `scoreCandidate()`. |
| Strategy pattern | Interchangeable `ScheduleStrategy` and `PredictionModel` objects. |
| Factory Method | `ApplianceFactory`, `PredictionModelFactory`, `StrategyFactory`. |
| Exception safety | Every error type derives from `VoltGuardException`; the CLI catches it per menu action, so a bad input never ends the program. RAII (`unique_ptr`, streams) handles cleanup. |

## 5. Access control and encapsulation strategy

* **private**: all data members of every class. Example: `Appliance::powerWatts_` can only
  be set in the constructor, which validates it; there is no setter, so an appliance can
  never become invalid after creation.
* **protected**: hooks meant only for subclasses: `PredictionModel::doPredict()`,
  `PredictionModel::buildDailyOccupancy()`, `ScheduleStrategy::scoreCandidate()`,
  `orderAppliances()`, `selectionReason()`, and the protected constructors of the two
  abstract bases.
* **public**: the operations other layers need (getters, `predict()`, `generate()`,
  `bestPlacement()` for the resolver, engine workflow methods).
* `final` on every concrete leaf class prevents unintended further derivation.
* Read-only views: `HouseholdProfile::appliances()` returns `std::vector<const Appliance*>`;
  `SchedulerEngine::household()` returns `const HouseholdProfile&`. All mutation goes
  through validating methods (`setMaxLoadWatts()`, `addAppliance()`).
* `ScheduleBlock`, `ComparisonRow`, `ZoneSummary`, `PlanResult`, `DataSet` are plain data
  carriers (structs with public fields), used only to move results between layers.

## 6. Algorithms

### 6.1 Discretisation

The day has 96 slots of 15 minutes (`TimeSlot`, half-open `[start, end)`).
Outage records are rounded **outward** (an outage at 09:10–09:50 covers 09:00–10:00).
Appliance windows are rounded **inward** (07:10–09:50 becomes 07:15–09:45), so a placement
never leaves the user's window. Durations round up to whole slots. `23:59` means end of day.

### 6.2 Prediction (per selected zone)

* Observed day = a date with at least one valid record of the zone. A `NONE,NONE` row
  records a day that was observed with no outage. Dates with no row are **missing** and are
  excluded from the denominators (proposal D.1).
* Historical Frequency: `P(t) = outage days in t / observed days × 100`.
* Seven-Day Weighted Adaptive: window = the 7 calendar days ending on the zone's newest
  record; weight `w = 7 − age` (newest 7, oldest 1);
  `P(t) = Σ wᵢ·Oᵢ(t) / Σ wᵢ × 100` over observed days in the window.
* Fixed Feeder: pattern intervals get 100 %, all others 0 %.
* Risk bands: low `< 30 %`, moderate `30 % – < 70 %`, high `≥ 70 %`. A predicted outage-risk
  window is a run of consecutive slots with risk ≥ 30 %.

### 6.3 Scheduling

For every appliance (in the strategy's order) every block of the required length inside
its window is a candidate. Candidates that break a hard constraint are discarded. The rest
are scored with a lexicographic key; the lowest key wins.

| Strategy | Order | Key |
|---|---|---|
| Priority-First | priority, then wattage | risk tier, category penalty, start slot |
| Peak-Load-Balancing | wattage (largest first), then priority | risk tier, peak load in block, category penalty, average load in block, start slot |
| Minimize-Disruption | priority, then risk sensitivity | risk tier, sensitivity-weighted exposure, category penalty, start slot |

* Risk tier (shared soft constraint): 0 = block avoids every interval ≥ 30 %, 1 = touches
  moderate risk only, 2 = touches high risk. A tier > 0 placement is used only when no
  lower tier is feasible, and it is flagged `Scheduled (Risk Warning)`.
* Category penalty: 0 for shiftable and time-bound loads; for `UPSUnit` the number of hours
  between the end of charging and the next predicted outage window, so charging finishes
  just before the outage.
* Exposure (risk-hours) = Σ over the block's slots of `risk/100 × 0.25 h`.
* Conflict resolution: for each unscheduled task (most important first), try moving one
  placed task (least important first) to another feasible slot so both fit. The move is
  kept only if `ConstraintChecker::audit()` passes, so a repair never unschedules anything.
* If no feasible block exists the task is reported `Unscheduled` with the reason from
  `ConstraintChecker::diagnoseUnschedulable()`.

The heuristics are greedy and do not guarantee a global optimum (proposal J.6).

## 7. File formats

| File | Columns | Notes |
|---|---|---|
| `Appliances.csv` | `Id,Name,Category,PowerWatts,DurationMinutes,Priority,EarliestStart,LatestEnd` | Category `Shiftable`, `TimeBound` or `Backup`. Priority 1 = most important. |
| `Outages.csv` | `Date,StartTime,EndTime,ZoneId` | `NONE,NONE` = observed day without outage. Produced by the QGIS spatial join. |
| `ZoneProfiles.csv` | `ZoneId,ZoneName` | Produced from the zone polygon attributes. |
| `GeneratedSchedule.csv` | `ZoneId,PredictionModel,Strategy,ApplianceId,Appliance,Category,PowerWatts,Priority,StartTime,EndTime,Status,PeakRiskPercent,RiskExposureHours,Explanation` | Written after every generated plan. |

Lines starting with `#` and blank lines are ignored; quoted fields with commas are supported.
