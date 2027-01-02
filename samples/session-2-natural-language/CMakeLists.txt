cmake_minimum_required(VERSION 3.16)
project(horug_natural_language C)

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

add_executable(nlp_reference main.c nlp.c)
target_link_libraries(nlp_reference PRIVATE horug_runtime)
target_compile_definitions(nlp_reference PRIVATE
    HORUG_DEFINITION_PATH="${CMAKE_CURRENT_SOURCE_DIR}/english_subset.horg")

enable_testing()
add_test(NAME nlp_documented_corpus COMMAND nlp_reference --corpus)
add_test(NAME nlp_example_declarative
    COMMAND nlp_reference --text "The player kicks the ball.")
add_test(NAME nlp_example_question
    COMMAND nlp_reference --text "Is the device connected?")
add_test(NAME nlp_example_command
    COMMAND nlp_reference --text "Open the door.")
