cmake_minimum_required(VERSION 3.16)
project(horug_npc_behaviour C)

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

add_executable(npc_world main.c ../common/horug_sequence.c)
target_link_libraries(npc_world PRIVATE horug_runtime)
target_include_directories(npc_world PRIVATE ../common)
target_compile_definitions(npc_world PRIVATE
    GUARD_HORG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/guard.horg"
    MERCHANT_HORG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/merchant.horg"
    QUEST_HORG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/quest_giver.horg")

enable_testing()
add_test(NAME npc_scenarios_and_isolation COMMAND npc_world --self-test)
add_test(NAME npc_reproducible_interactions COMMAND npc_world --determinism-test)
