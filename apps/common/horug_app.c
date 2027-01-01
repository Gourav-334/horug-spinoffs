#include "horug_app.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_error(char *error, size_t capacity, const char *message)
{
    if (error != NULL && capacity > 0) {
        (void)snprintf(error, capacity, "%s", message);
    }
}

void horug_app_machine_init(horug_app_machine *target)
{
    if (target == NULL) {
        return;
    }
    target->machine.start_state = -1;
    target->machine.total_states = 0;
    target->machine.states = NULL;
    target->loaded = false;
}

void horug_app_result_init(horug_app_result *result)
{
    if (result == NULL) {
        return;
    }
    result->final_state = NULL;
    result->accepted = false;
    result->trace.head = NULL;
    result->trace.tail = NULL;
    result->trace.total_nodes = 0;
}

static bool load_one_definition(
    horug_app_machine *target,
    const char *filepath,
    char *error,
    size_t error_capacity)
{
    FILE *file = fopen(filepath, "rb");
    if (file == NULL) {
        set_error(error, error_capacity, "could not open HORUG definition");
        return false;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        set_error(error, error_capacity, "could not seek HORUG definition");
        return false;
    }
    long end = ftell(file);
    if (end < 0 || (uintmax_t)end >= (uintmax_t)SIZE_MAX) {
        fclose(file);
        set_error(error, error_capacity, "HORUG definition is too large");
        return false;
    }
    if (fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        set_error(error, error_capacity, "could not rewind HORUG definition");
        return false;
    }

    size_t size = (size_t)end;
    char *contents = malloc(size + 1);
    if (contents == NULL) {
        fclose(file);
        set_error(error, error_capacity, "could not allocate HORUG definition buffer");
        return false;
    }
    size_t read_count = fread(contents, 1, size, file);
    bool read_ok = read_count == size && ferror(file) == 0;
    bool close_ok = fclose(file) == 0;
    if (!read_ok || !close_ok) {
        free(contents);
        set_error(error, error_capacity, "could not read HORUG definition");
        return false;
    }
    contents[size] = '\0';

    int parser_status = horug_byte_proc(
        &target->machine, (char *)filepath, contents, false);
    free(contents);

    /* horug_byte_proc returns 0 for a valid terminal parser state and also
       returns false (0) for in-loop parse errors. On parse failure it erases
       the target machine. The parser's only valid terminal statuses are 0/1. */
    bool has_machine = target->machine.states != NULL &&
        target->machine.total_states > 0 && target->machine.start_state >= 0;
    if (!has_machine || (parser_status != 0 && parser_status != 1)) {
        set_error(error, error_capacity, "HORUG rejected the definition");
        return false;
    }
    return true;
}

static bool trace_string_sizes_are_safe(
    const horug *machine,
    char *error,
    size_t error_capacity)
{
    if (machine->states == NULL || machine->total_states <= 0 ||
        machine->start_state < 0 || machine->start_state >= machine->total_states) {
        set_error(error, error_capacity, "HORUG parser returned an incomplete machine");
        return false;
    }

    for (int i = 0; i < machine->total_states; ++i) {
        const horug_state *state = &machine->states[i];
        if (state->name == NULL) {
            set_error(error, error_capacity, "HORUG machine contains an unnamed state");
            return false;
        }
        if (state->total_trans < 0 || state->map.total_nodes != state->total_trans) {
            set_error(error, error_capacity, "HORUG transition count does not match its map");
            return false;
        }
        size_t source_length = strlen(state->name);
        const horug_map_node *transition = state->map.head;
        for (int j = 0; j < state->total_trans; ++j) {
            if (transition == NULL || transition->trans < 0 ||
                transition->trans >= machine->total_states ||
                machine->states[transition->trans].name == NULL) {
                set_error(error, error_capacity, "HORUG machine contains an invalid transition");
                return false;
            }
            if (strlen(machine->states[transition->trans].name) > source_length) {
                set_error(error, error_capacity,
                          "destination state names must not be longer than source names for v1.0.3 trace safety");
                return false;
            }
            transition = transition->next;
        }
        if (state->else_trans >= 0 &&
            (state->else_trans >= machine->total_states ||
             machine->states[state->else_trans].name == NULL)) {
            set_error(error, error_capacity, "HORUG machine contains an invalid fallback transition");
            return false;
        }
        if (state->else_trans >= 0 &&
            strlen(machine->states[state->else_trans].name) > source_length) {
            set_error(error, error_capacity,
                      "fallback destination name is too long for v1.0.3 trace safety");
            return false;
        }
    }
    return true;
}

static bool normalize_map_counts(horug *machine)
{
    for (int i = 0; i < machine->total_states; ++i) {
        horug_state *state = &machine->states[i];
        if (state->total_trans < 0) {
            return false;
        }
        if (state->total_trans == 0) {
            state->map.head = NULL;
            state->map.tail = NULL;
            state->map.total_nodes = 0;
            continue;
        }

        horug_map_node *node = state->map.head;
        horug_map_node *last = NULL;
        for (int j = 0; j < state->total_trans; ++j) {
            if (node == NULL) {
                return false;
            }
            last = node;
            node = node->next;
        }
        if (node != NULL) {
            return false;
        }
        state->map.tail = last;
        state->map.total_nodes = state->total_trans;
    }
    return true;
}

bool horug_app_machine_load(
    horug_app_machine *target,
    const char *const filepaths[],
    size_t file_count,
    char *error,
    size_t error_capacity)
{
    if (target == NULL || filepaths == NULL || file_count == 0 ||
        file_count > (size_t)INT_MAX) {
        set_error(error, error_capacity, "invalid HORUG load arguments");
        return false;
    }
    if (target->loaded || target->machine.states != NULL) {
        set_error(error, error_capacity, "destroy the existing HORUG machine before loading another");
        return false;
    }

    for (size_t i = 0; i < file_count; ++i) {
        if (filepaths[i] == NULL ||
            !load_one_definition(target, filepaths[i], error, error_capacity)) {
            horug_app_machine_destroy(target);
            return false;
        }
    }
    if (!normalize_map_counts(&target->machine)) {
        horug_app_machine_destroy(target);
        set_error(error, error_capacity, "HORUG parser returned an inconsistent transition map");
        return false;
    }
    if (!trace_string_sizes_are_safe(&target->machine, error, error_capacity)) {
        horug_app_machine_destroy(target);
        return false;
    }
    target->loaded = true;
    return true;
}

bool horug_app_execute(
    const horug_app_machine *target,
    const char *const symbols[],
    size_t symbol_count,
    horug_app_result *result,
    char *error,
    size_t error_capacity)
{
    if (target == NULL || !target->loaded || result == NULL ||
        (symbol_count > 0 && symbols == NULL) || symbol_count > (size_t)INT_MAX) {
        set_error(error, error_capacity, "invalid HORUG execution arguments");
        return false;
    }
    if (result->final_state != NULL || result->trace.head != NULL ||
        result->trace.tail != NULL || result->trace.total_nodes != 0) {
        set_error(error, error_capacity, "destroy the previous HORUG result before reusing it");
        return false;
    }

    char **mutable_symbols = NULL;
    if (symbol_count > 0) {
        mutable_symbols = malloc(symbol_count * sizeof(*mutable_symbols));
        if (mutable_symbols == NULL) {
            set_error(error, error_capacity, "could not allocate symbol array");
            return false;
        }
        for (size_t i = 0; i < symbol_count; ++i) {
            if (symbols[i] == NULL) {
                free(mutable_symbols);
                set_error(error, error_capacity, "symbol array contains NULL");
                return false;
            }
            mutable_symbols[i] = (char *)symbols[i];
        }
    }

    horug_state *final_state = horug_str_test(
        target->machine, mutable_symbols, (int)symbol_count, &result->trace, false);
    free(mutable_symbols);
    if (final_state == NULL || final_state->name == NULL) {
        set_error(error, error_capacity, "HORUG execution did not return a state");
        horug_app_result_destroy(result);
        return false;
    }

    size_t name_length = strlen(final_state->name);
    result->final_state = malloc(name_length + 1);
    if (result->final_state == NULL) {
        set_error(error, error_capacity, "could not allocate final state result");
        horug_app_result_destroy(result);
        return false;
    }
    memcpy(result->final_state, final_state->name, name_length + 1);
    result->accepted = final_state->type[ACCEPT_STATE];
    return true;
}

void horug_app_result_destroy(horug_app_result *result)
{
    if (result == NULL) {
        return;
    }
    horug_log_node *node = result->trace.head;
    while (node != NULL) {
        horug_log_node *next = node->next;
        free(node->cur_state);
        free(node->sym);
        free(node->trans_state);
        free(node);
        node = next;
    }
    free(result->final_state);
    result->final_state = NULL;
    result->accepted = false;
    result->trace.head = NULL;
    result->trace.tail = NULL;
    result->trace.total_nodes = 0;
}

void horug_app_machine_destroy(horug_app_machine *target)
{
    if (target == NULL) {
        return;
    }
    if (target->machine.states != NULL) {
        for (int i = 0; i < target->machine.total_states; ++i) {
            horug_state *state = &target->machine.states[i];
            horug_map_node *node = state->map.head;
            for (int j = 0; j < state->total_trans && node != NULL; ++j) {
                horug_map_node *next = node->next;
                free(node->sym);
                free(node);
                node = next;
            }
            free(state->name);
        }
        free(target->machine.states);
    }
    target->machine.start_state = -1;
    target->machine.total_states = 0;
    target->machine.states = NULL;
    target->loaded = false;
}
