cmake_minimum_required(VERSION 3.14)
project(test_sequencer CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(test_sequencer
    main.cpp
    src/sequencer/sequencer.cpp
    src/module/telemetry.cpp
)
target_include_directories(test_sequencer PRIVATE ${CMAKE_SOURCE_DIR})

find_package(GTest REQUIRED)
add_executable(run_tests
    tests/test_sequencer.cpp
    src/sequencer/sequencer.cpp
    src/module/telemetry.cpp
)
target_include_directories(run_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(run_tests GTest::GTest GTest::Main)

enable_testing()
add_test(NAME sequencer_tests COMMAND run_tests)