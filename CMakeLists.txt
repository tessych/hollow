cmake_minimum_required(VERSION 3.28)
project(hollow LANGUAGES CXX)

add_library(hollow_core INTERFACE)
target_compile_features(hollow_core INTERFACE cxx_std_23)
target_include_directories(hollow_core INTERFACE core/include)

find_package(nlohmann_json 3.9 CONFIG REQUIRED)
add_library(hollow_sdk STATIC sdk/compare.cpp sdk/import.cpp sdk/html.cpp sdk/json.cpp
    sdk/sanitizer.cpp sdk/sarif.cpp)
target_include_directories(hollow_sdk PUBLIC sdk/include)
target_link_libraries(hollow_sdk PUBLIC hollow_core PRIVATE nlohmann_json::nlohmann_json)

add_library(hollow_coverage STATIC coverage/lcov.cpp coverage/llvm_json.cpp)
target_include_directories(hollow_coverage PUBLIC coverage/include)
target_link_libraries(hollow_coverage PUBLIC hollow_sdk PRIVATE nlohmann_json::nlohmann_json)

find_package(SQLite3 REQUIRED)
add_library(hollow_storage STATIC storage/report_store.cpp)
target_include_directories(hollow_storage PUBLIC storage/include)
target_link_libraries(hollow_storage PUBLIC hollow_sdk PRIVATE SQLite::SQLite3)

add_executable(hollow_cli cli/main.cpp)
target_link_libraries(hollow_cli PRIVATE hollow_coverage hollow_storage hollow_sdk)
set_target_properties(hollow_cli PROPERTIES OUTPUT_NAME hollow)

include(CTest)
if(BUILD_TESTING)
    add_executable(hollow_sanitizer_tests tests/sanitizer.cpp)
    target_link_libraries(hollow_sanitizer_tests PRIVATE hollow_sdk)
    add_test(NAME sanitizer_import COMMAND hollow_sanitizer_tests)
    add_executable(hollow_diagnostics_tests tests/diagnostics.cpp)
    target_link_libraries(hollow_diagnostics_tests PRIVATE hollow_sdk)
    add_test(NAME diagnostic_groups COMMAND hollow_diagnostics_tests)
    add_executable(hollow_project_tests tests/project.cpp)
    target_link_libraries(hollow_project_tests PRIVATE hollow_storage)
    add_test(NAME project_storage COMMAND hollow_project_tests)
endif()
