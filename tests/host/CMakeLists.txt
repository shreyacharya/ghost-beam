# Host unit tests for the portable gb_core component (gcc on the PC, no ESP-IDF).
cmake_minimum_required(VERSION 3.16)
project(ghost_beam_host_tests C)
set(CMAKE_C_STANDARD 11)
add_compile_options(-Wall -Wextra -Werror)
enable_testing()

add_library(unity STATIC unity/src/unity.c)
target_include_directories(unity PUBLIC unity/src)

set(GB_CORE ${CMAKE_CURRENT_LIST_DIR}/../../components/gb_core)

function(add_unity_test name)
    cmake_parse_arguments(T "" "" "SOURCES;INCLUDES" ${ARGN})
    add_executable(${name} ${name}.c ${T_SOURCES})
    target_include_directories(${name} PRIVATE ${T_INCLUDES})
    target_link_libraries(${name} PRIVATE unity m)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_unity_test(test_smoke)
add_unity_test(test_frame
    SOURCES ${GB_CORE}/src/gb_frame.c
    INCLUDES ${GB_CORE}/include)
add_unity_test(test_csi
    SOURCES ${GB_CORE}/src/gb_csi.c
    INCLUDES ${GB_CORE}/include)
add_unity_test(test_calib
    SOURCES ${GB_CORE}/src/gb_calib.c ${GB_CORE}/src/gb_params.c ${GB_CORE}/src/gb_csi.c
    INCLUDES ${GB_CORE}/include)
set(GB_DET_SRCS ${GB_CORE}/src/gb_detector.c ${GB_CORE}/src/gb_calib.c ${GB_CORE}/src/gb_params.c ${GB_CORE}/src/gb_csi.c)
add_unity_test(test_detector SOURCES ${GB_DET_SRCS} INCLUDES ${GB_CORE}/include)
add_unity_test(test_arming SOURCES ${GB_CORE}/src/gb_arming.c INCLUDES ${GB_CORE}/include)
add_unity_test(test_policy SOURCES ${GB_CORE}/src/gb_policy.c INCLUDES ${GB_CORE}/include)
add_unity_test(test_csvline SOURCES ${GB_CORE}/src/gb_csvline.c ${GB_DET_SRCS} INCLUDES ${GB_CORE}/include)

# Replay a recorded CSV,raw file through the detector (tools/replay); smoke-tested on a synthetic file.
add_executable(gb_replay ${CMAKE_CURRENT_LIST_DIR}/../../tools/replay/replay.c ${GB_CORE}/src/gb_csvline.c ${GB_DET_SRCS})
target_include_directories(gb_replay PRIVATE ${GB_CORE}/include)
target_link_libraries(gb_replay PRIVATE m)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(SYNTH ${CMAKE_CURRENT_BINARY_DIR}/raw-synthetic.csv)
add_test(NAME replay_make_synthetic
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_LIST_DIR}/../../tools/replay/make_synthetic.py ${SYNTH})
set_tests_properties(replay_make_synthetic PROPERTIES FIXTURES_SETUP synthetic)
add_test(NAME replay_synthetic COMMAND gb_replay ${SYNTH})
set_tests_properties(replay_synthetic PROPERTIES FIXTURES_REQUIRED synthetic
    PASS_REGULAR_EXPRESSION "calibrations=1 crossings=1 obstructions=0")
add_unity_test(test_chan SOURCES ${GB_CORE}/src/gb_chan.c ${GB_CORE}/src/gb_policy.c INCLUDES ${GB_CORE}/include)
add_unity_test(test_mac SOURCES ${GB_CORE}/src/gb_mac.c INCLUDES ${GB_CORE}/include)
add_unity_test(test_join SOURCES ${GB_CORE}/src/gb_join.c INCLUDES ${GB_CORE}/include)
add_unity_test(test_press SOURCES ${GB_CORE}/src/gb_press.c INCLUDES ${GB_CORE}/include)
