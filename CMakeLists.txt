cmake_minimum_required(VERSION 3.16)
project(horug_spinoffs C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/eflam/c/include/eflam_horug.h")
    message(FATAL_ERROR "EFLAM submodule missing. Run: git submodule update --init --recursive")
endif()

file(GLOB_RECURSE EFLAM_HORUG_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/eflam/c/src/horug/*.c")
list(FILTER EFLAM_HORUG_SOURCES EXCLUDE REGEX "/horug_add_sym\\.c$")
list(APPEND EFLAM_HORUG_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/eflam/c/src/utils/char_to_str_pump.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/eflam/c/src/utils/char_serial.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/apps/common/horug_add_sym_compat.c")

add_library(eflam_horug STATIC ${EFLAM_HORUG_SOURCES})
target_include_directories(eflam_horug PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/eflam/c/include")

add_library(horug_app STATIC apps/common/horug_app.c)
target_include_directories(horug_app PUBLIC apps/common)
target_link_libraries(horug_app PUBLIC eflam_horug)

add_executable(horug_foundation examples/foundation/main.c)
target_link_libraries(horug_foundation PRIVATE horug_app)

enable_testing()
add_test(NAME foundation_accepts_go
    COMMAND horug_foundation "${CMAKE_CURRENT_SOURCE_DIR}/examples/foundation/controller.eflam" GO)
add_test(NAME foundation_rejects_unknown
    COMMAND horug_foundation "${CMAKE_CURRENT_SOURCE_DIR}/examples/foundation/controller.eflam" INVALID)
set_tests_properties(foundation_rejects_unknown PROPERTIES WILL_FAIL TRUE)
add_test(NAME foundation_rejects_invalid_definition
    COMMAND horug_foundation "${CMAKE_CURRENT_SOURCE_DIR}/examples/foundation/invalid.eflam" GO)
set_tests_properties(foundation_rejects_invalid_definition PROPERTIES WILL_FAIL TRUE)
add_test(NAME foundation_rejects_unsafe_trace_names
    COMMAND horug_foundation "${CMAKE_CURRENT_SOURCE_DIR}/examples/foundation/unsafe_names.eflam" GO)
set_tests_properties(foundation_rejects_unsafe_trace_names PROPERTIES WILL_FAIL TRUE)
