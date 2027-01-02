cmake_minimum_required(VERSION 3.16)
project(horug_information_extraction C)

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

add_executable(log_extractor main.c ../common/horug_sequence.c)
target_link_libraries(log_extractor PRIVATE horug_runtime)
target_include_directories(log_extractor PRIVATE ../common)
target_compile_definitions(log_extractor PRIVATE
    EXTRACTION_HORG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/log_entities.horg")

enable_testing()
add_test(NAME extraction_annotated_corpus COMMAND log_extractor --evaluate)
add_test(NAME extraction_multiple_entities
    COMMAND log_extractor --text "2026-12-31 10:30:00 ERROR service=database code=503 host=192.168.1.10 user=ops@example.com retry=3.5")
add_test(NAME extraction_invalid_ipv4
    COMMAND log_extractor --text "host=999.1.1.1")
