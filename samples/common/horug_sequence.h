#ifndef HORUG_SEQUENCE_H
#define HORUG_SEQUENCE_H

#include <stdbool.h>
#include <stddef.h>

#include "horug/horug_elem/horug_unit.h"

#define HORUG_SEQUENCE_MAX_EVENTS 128
#define HORUG_SEQUENCE_STATE_CAPACITY 64
#define HORUG_SEQUENCE_TRACE_CAPACITY 8192

/* Replay a host-owned event history through HORUG and return its final state. */
bool horug_sequence_replay(horug machine, const char *const events[], size_t count,
                           char *final_state, size_t state_capacity,
                           char *trace, size_t trace_capacity);

#endif
