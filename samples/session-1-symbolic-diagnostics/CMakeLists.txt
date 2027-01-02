cmake_minimum_required(VERSION 3.16)
project(horug_symbolic_diagnostics C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(EFLAM_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/eflam")
if(NOT EXISTS "${EFLAM_ROOT}/c/include/horug/horug_str_test.h")
    message(FATAL_ERROR "EFLAM submodule missing; initialize third_party/eflam first")
endif()

file(GLOB_RECURSE HORUG_SOURCES CONFIGURE_DEPENDS
    "${EFLAM_ROOT}/c/src/horug/*.c")
list(APPEND HORUG_SOURCES
    "${EFLAM_ROOT}/c/src/utils/char_to_str_pump.c"
    "${EFLAM_ROOT}/c/src/utils/char_serial.c")

add_library(horug_runtime STATIC ${HORUG_SOURCES})
target_include_directories(horug_runtime PUBLIC "${EFLAM_ROOT}/c/include")

add_executable(symbolic_diagnostics main.c)
target_link_libraries(symbolic_diagnostics PRIVATE horug_runtime)
target_compile_definitions(symbolic_diagnostics PRIVATE
    HORUG_DEFINITION_PATH="${CMAKE_CURRENT_SOURCE_DIR}/diagnostics.horg")

enable_testing()
add_test(NAME diagnostics_configuration_failure
    COMMAND symbolic_diagnostics --case configuration-failure)
add_test(NAME diagnostics_missing_fact
    COMMAND symbolic_diagnostics --case missing)
add_test(NAME diagnostics_contradiction
    COMMAND symbolic_diagnostics --case contradictory)
add_test(NAME diagnostics_no_power
    COMMAND symbolic_diagnostics --case no-power)
add_test(NAME diagnostics_healthy
    COMMAND symbolic_diagnostics --case healthy)
add_test(NAME diagnostics_local_interface_failure
    COMMAND symbolic_diagnostics --case local-failure)
add_test(NAME diagnostics_upstream_failure
    COMMAND symbolic_diagnostics --case upstream)
add_test(NAME diagnostics_deterministic
    COMMAND symbolic_diagnostics --case configuration-failure --check-determinism)
