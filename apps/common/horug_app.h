#ifndef HORUG_APP_H
#define HORUG_APP_H

#include "eflam_horug.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct horug_app_machine {
    horug machine;
    bool loaded;
} horug_app_machine;

typedef struct horug_app_result {
    char *final_state;
    bool accepted;
    horug_log_ll trace;
} horug_app_result;

void horug_app_machine_init(horug_app_machine *target);
void horug_app_result_init(horug_app_result *result);

/* Initialize before first load; destroy a loaded machine before reloading.
   Definitions are read into NUL-terminated buffers and parsed by HORUG. */
bool horug_app_machine_load(
    horug_app_machine *target,
    const char *const filepaths[],
    size_t file_count,
    char *error,
    size_t error_capacity);

/* Pass an initialized, empty result. Destroy it before reusing it. */
bool horug_app_execute(
    const horug_app_machine *target,
    const char *const symbols[],
    size_t symbol_count,
    horug_app_result *result,
    char *error,
    size_t error_capacity);

void horug_app_result_destroy(horug_app_result *result);
void horug_app_machine_destroy(horug_app_machine *target);

#endif
