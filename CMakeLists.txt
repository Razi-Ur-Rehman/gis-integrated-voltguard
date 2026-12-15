cmake_minimum_required(VERSION 3.15)
project(VoltGuard VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
endif()

# ---------------------------------------------------------------------------
# Core library: business logic + data layer + presentation helpers.
# The executable and the tests both link against it.
# ---------------------------------------------------------------------------
set(VOLTGUARD_SOURCES
    # core utilities
    src/core/Date.cpp
    src/core/StringUtils.cpp
    src/core/TimeSlot.cpp
    # domain models
    src/models/Appliance.cpp
    src/models/ApplianceFactory.cpp
    src/models/ApplianceTypes.cpp
    src/models/FeederPattern.cpp
    src/models/HouseholdProfile.cpp
    src/models/RiskProfile.cpp
    src/models/Schedule.cpp
    src/models/ZoneAndOutage.cpp
    # business logic
    src/prediction/PredictionModels.cpp
    src/spatial/SpatialRiskAnalyzer.cpp
    src/scheduling/ConflictResolver.cpp
    src/scheduling/ConstraintChecker.cpp
    src/scheduling/ScheduleComparator.cpp
    src/scheduling/SchedulerEngine.cpp
    src/scheduling/ScheduleStrategy.cpp
    src/scheduling/Strategies.cpp
    # data layer
    src/data/CSVHandler.cpp
    src/data/CsvTable.cpp
    src/data/DataValidator.cpp
    src/data/ValidationReport.cpp
    # presentation layer
    src/presentation/AppOptions.cpp
    src/presentation/ConsoleInput.cpp
    src/presentation/ScheduleRenderer.cpp
    src/presentation/VoltGuardCLI.cpp
)

add_library(voltguard_lib STATIC ${VOLTGUARD_SOURCES})
target_include_directories(voltguard_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_executable(voltguard src/main.cpp)
target_link_libraries(voltguard PRIVATE voltguard_lib)

# Copy the sample data next to the executable so it runs from the build folder.
add_custom_command(TARGET voltguard POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/data $<TARGET_FILE_DIR:voltguard>/data)

# ---------------------------------------------------------------------------
# Tests (custom assertion harness, run with ctest)
# ---------------------------------------------------------------------------
option(VOLTGUARD_BUILD_TESTS "Build the unit and integration tests" ON)
if(VOLTGUARD_BUILD_TESTS)
    enable_testing()
    set(TEST_DEFS
        VOLTGUARD_SAMPLE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
        VOLTGUARD_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures"
        VOLTGUARD_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}/test_output")
    # Scratch folders for exported test schedules (keeps data/ untouched).
    file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/test_output/sample_copy)

    add_executable(unit_tests
        tests/TestMain.cpp
        tests/unit/test_core.cpp
        tests/unit/test_models.cpp
        tests/unit/test_prediction.cpp
        tests/unit/test_spatial.cpp
        tests/unit/test_constraints.cpp
        tests/unit/test_strategies.cpp
        tests/unit/test_data.cpp)
    target_link_libraries(unit_tests PRIVATE voltguard_lib)
    target_include_directories(unit_tests PRIVATE tests)
    target_compile_definitions(unit_tests PRIVATE ${TEST_DEFS})

    add_executable(integration_tests
        tests/TestMain.cpp
        tests/integration/test_workflow.cpp)
    target_link_libraries(integration_tests PRIVATE voltguard_lib)
    target_include_directories(integration_tests PRIVATE tests)
    target_compile_definitions(integration_tests PRIVATE ${TEST_DEFS})

    add_test(NAME unit_tests COMMAND unit_tests)
    add_test(NAME integration_tests COMMAND integration_tests)
endif()
