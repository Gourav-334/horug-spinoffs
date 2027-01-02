#include "horug_sequence.h"

#include "horug/horug_log/horug_log_clean.h"
#include "horug/horug_str_test.h"

#include <stdio.h>
#include <string.h>

bool horug_sequence_replay(horug machine, const char *const events[], size_t count,
                           char *final_state, size_t state_capacity,
                           char *trace, size_t trace_capacity)
{
    if (!final_state || state_capacity == 0 || count > HORUG_SEQUENCE_MAX_EVENTS ||
        (count > 0 && !events)) return false;
    final_state[0] = '\0';
    if (trace && trace_capacity > 0) trace[0] = '\0';

    char *symbols[HORUG_SEQUENCE_MAX_EVENTS];
    for (size_t i = 0; i < count; ++i) symbols[i] = (char *)events[i];

    horug_log_ll log = {.head = NULL, .tail = NULL, .total_nodes = 0};
    horug_state *state = horug_str_test(machine, symbols, (int)count, &log, false);
    bool complete = state != NULL && log.total_nodes == (int)count + 1;
    if (state) snprintf(final_state, state_capacity, "%s", state->name);

    if (trace && trace_capacity > 0) {
        size_t used = 0;
        for (horug_log_node *node = log.head; node; node = node->next) {
            if (node->sym && node->trans_state && used < trace_capacity) {
                int written = snprintf(trace + used, trace_capacity - used,
                    "%s --[%s]--> %s\n", node->cur_state, node->sym, node->trans_state);
                if (written > 0) {
                    size_t added = (size_t)written;
                    used += added < trace_capacity - used
                        ? added : trace_capacity - used - 1;
                }
            }
        }
    }
    horug_log_clean(&log, false);
    return complete;
}
