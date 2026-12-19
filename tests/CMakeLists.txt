find_package(GTest REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
include(GoogleTest)
add_executable(tracker_unit unit/rules.cpp)
target_include_directories(tracker_unit PRIVATE "${PROJECT_SOURCE_DIR}")
target_link_libraries(tracker_unit PRIVATE GTest::gtest_main drogon)
gtest_discover_tests(tracker_unit PROPERTIES LABELS unit)

add_test(NAME api.integration COMMAND Python3::Interpreter
    "${CMAKE_CURRENT_SOURCE_DIR}/integration.py")
set_tests_properties(api.integration PROPERTIES LABELS integration TIMEOUT 180
    ENVIRONMENT "BACKEND_BINARY=$<TARGET_FILE:time_tracker_backend>")

if(TRACKER_COVERAGE)
    foreach(target tracker_unit time_tracker_backend)
        target_compile_options(${target} PRIVATE -O0 -g --coverage)
        target_link_options(${target} PRIVATE --coverage)
    endforeach()
endif()
