cmake_minimum_required(VERSION 3.16)
project(horug_intent_router C)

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

add_executable(intent_router main.c ../common/horug_sequence.c
    ../session-2-natural-language/nlp.c)
target_link_libraries(intent_router PRIVATE horug_runtime)
target_include_directories(intent_router PRIVATE
    ../common ../session-2-natural-language)
target_compile_definitions(intent_router PRIVATE
    INTENT_HORG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/intents.horg")

enable_testing()
add_test(NAME intent_labeled_dataset COMMAND intent_router --evaluate)
add_test(NAME intent_supported_paraphrase
    COMMAND intent_router --text "could you start the service")
add_test(NAME intent_conflicting_commands
    COMMAND intent_router --text "start the service and stop the service")
