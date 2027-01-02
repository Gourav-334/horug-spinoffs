#define _POSIX_C_SOURCE 200809L

#include "horug/horug_create.h"
#include "horug/horug_erase.h"
#include "horug/horug_engine/horug_byte_proc.h"
#include "horug/horug_log/horug_log_clean.h"
#include "horug/horug_str_test.h"

#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_SYMBOLS 4
#define MAX_TRACE 4096
#define MAX_ROUNDS 8
#define BENCHMARK_RUNS 5000

typedef enum {
    PRED_UNKNOWN,
    PRED_TRUE,
    PRED_FALSE,
    PRED_CONFLICT
} PredicateValue;

typedef enum {
    FACT_DEVICE_HAS_POWER,
    FACT_NETWORK_UNREACHABLE,
    FACT_LOCAL_INTERFACE_ACTIVE,
    FACT_GATEWAY_UNREACHABLE,
    FACT_COUNT
} FactId;

typedef struct {
    bool positive[FACT_COUNT];
    bool negative[FACT_COUNT];
} FactStore;

typedef struct {
    char *symbols[MAX_SYMBOLS];
    int count;
} SymbolPath;

typedef struct {
    char text[MAX_TRACE];
    size_t used;
} Trace;

typedef struct {
    PredicateValue values[FACT_COUNT];
    unsigned derived;
    char conclusion[64];
    Trace explanation;
} Inference;

typedef struct {
    const char *name;
    unsigned bit;
    const char *explanation;
} DerivedFact;

static const DerivedFact derived_facts[] = {
    {"network_triage_required", 1u << 0, "Powered device and unreachable network require link and gateway checks."},
    {"device_power_failure", 1u << 1, "The explicit power predicate is false."},
    {"network_path_operational", 1u << 2, "The explicit network-unreachable predicate is false."},
    {"local_interface_failure", 1u << 3, "The network is unreachable and the local interface is inactive."},
    {"potential_network_configuration_failure", 1u << 4, "Power, local interface, and gateway checks indicate a configuration failure."},
    {"upstream_service_failure", 1u << 5, "The gateway is reachable, so the failure is beyond the local gateway."}
};

static void trace_add(Trace *trace, const char *format, ...)
{
    if (trace->used >= sizeof(trace->text)) return;
    va_list args;
    va_start(args, format);
    int n = vsnprintf(trace->text + trace->used,
                      sizeof(trace->text) - trace->used, format, args);
    va_end(args);
    if (n > 0) {
        size_t added = (size_t)n;
        trace->used += added < sizeof(trace->text) - trace->used
            ? added : sizeof(trace->text) - trace->used - 1;
    }
}

static const char *predicate_name(FactId fact)
{
    static const char *names[] = {
        "device_has_power", "network_unreachable",
        "local_interface_active", "gateway_unreachable"
    };
    return names[fact];
}

static PredicateValue predicate_value(const FactStore *facts, FactId fact)
{
    bool yes = facts->positive[fact];
    bool no = facts->negative[fact];
    if (yes && no) return PRED_CONFLICT;
    if (yes) return PRED_TRUE;
    if (no) return PRED_FALSE;
    return PRED_UNKNOWN;
}

static const char *value_name(PredicateValue value)
{
    switch (value) {
        case PRED_TRUE: return "true";
        case PRED_FALSE: return "false";
        case PRED_CONFLICT: return "contradictory";
        default: return "unknown";
    }
}

static void observe(FactStore *facts, FactId fact, PredicateValue value)
{
    if (value == PRED_TRUE || value == PRED_CONFLICT) facts->positive[fact] = true;
    if (value == PRED_FALSE || value == PRED_CONFLICT) facts->negative[fact] = true;
}

static bool add_derived(Inference *result, unsigned bit, const char *name,
                        const char *explanation)
{
    if ((result->derived & bit) != 0) return false;
    result->derived |= bit;
    trace_add(&result->explanation, "  derived %s: %s\n", name, explanation);
    return true;
}

static Inference infer(const FactStore *facts)
{
    Inference result = {0};
    for (int i = 0; i < FACT_COUNT; ++i) {
        result.values[i] = predicate_value(facts, (FactId)i);
        trace_add(&result.explanation, "observe %s = %s\n",
                  predicate_name((FactId)i), value_name(result.values[i]));
        if (result.values[i] == PRED_CONFLICT) {
            trace_add(&result.explanation,
                      "stop: contradictory evidence blocks rule evaluation.\n");
            return result;
        }
    }

    /* Priority is source order. Fire one new fact, then restart at rule 1. */
    for (int round = 0; round < MAX_ROUNDS; ++round) {
        trace_add(&result.explanation, "round %d: scan rules by priority\n", round + 1);

        if (result.values[FACT_DEVICE_HAS_POWER] == PRED_FALSE) {
            trace_add(&result.explanation, "  R1 fired\n");
            add_derived(&result, 1u << 1, "device_power_failure",
                        derived_facts[1].explanation);
            snprintf(result.conclusion, sizeof(result.conclusion), "device_power_failure");
            break;
        }
        if (result.values[FACT_DEVICE_HAS_POWER] != PRED_TRUE) {
            trace_add(&result.explanation, "stop: power predicate is unknown.\n");
            break;
        }
        if (result.values[FACT_NETWORK_UNREACHABLE] == PRED_FALSE) {
            trace_add(&result.explanation, "  R2 fired\n");
            add_derived(&result, 1u << 2, "network_path_operational",
                        derived_facts[2].explanation);
            snprintf(result.conclusion, sizeof(result.conclusion), "network_path_operational");
            break;
        }
        if (result.values[FACT_NETWORK_UNREACHABLE] != PRED_TRUE) {
            trace_add(&result.explanation, "stop: network predicate is unknown.\n");
            break;
        }
        if ((result.derived & (1u << 0)) == 0) {
            trace_add(&result.explanation, "  R3 fired\n");
            (void)add_derived(&result, 1u << 0, "network_triage_required",
                              derived_facts[0].explanation);
            continue;
        }
        if (result.values[FACT_LOCAL_INTERFACE_ACTIVE] == PRED_FALSE) {
            trace_add(&result.explanation, "  R4 fired\n");
            add_derived(&result, 1u << 3, "local_interface_failure",
                        derived_facts[3].explanation);
            snprintf(result.conclusion, sizeof(result.conclusion), "local_interface_failure");
            break;
        }
        if (result.values[FACT_LOCAL_INTERFACE_ACTIVE] != PRED_TRUE) {
            trace_add(&result.explanation, "stop: local-interface predicate is unknown.\n");
            break;
        }
        if (result.values[FACT_GATEWAY_UNREACHABLE] == PRED_TRUE) {
            trace_add(&result.explanation, "  R5 fired\n");
            add_derived(&result, 1u << 4, "potential_network_configuration_failure",
                        derived_facts[4].explanation);
            snprintf(result.conclusion, sizeof(result.conclusion),
                     "potential_network_configuration_failure");
            break;
        }
        if (result.values[FACT_GATEWAY_UNREACHABLE] == PRED_FALSE) {
            trace_add(&result.explanation, "  R6 fired\n");
            add_derived(&result, 1u << 5, "upstream_service_failure",
                        derived_facts[5].explanation);
            snprintf(result.conclusion, sizeof(result.conclusion), "upstream_service_failure");
            break;
        }
        trace_add(&result.explanation, "stop: gateway predicate is unknown.\n");
        break;
    }
    return result;
}

static const char *power_symbol(PredicateValue value)
{
    switch (value) {
        case PRED_TRUE: return "POWER_ON";
        case PRED_FALSE: return "POWER_OFF";
        case PRED_CONFLICT: return "POWER_CONFLICT";
        default: return "POWER_UNKNOWN";
    }
}

static const char *network_symbol(PredicateValue unreachable)
{
    switch (unreachable) {
        case PRED_TRUE: return "NETWORK_DOWN";
        case PRED_FALSE: return "NETWORK_UP";
        case PRED_CONFLICT: return "NETWORK_CONFLICT";
        default: return "NETWORK_UNKNOWN";
    }
}

static const char *local_symbol(PredicateValue active)
{
    switch (active) {
        case PRED_TRUE: return "LOCAL_ACTIVE";
        case PRED_FALSE: return "LOCAL_INACTIVE";
        case PRED_CONFLICT: return "LOCAL_CONFLICT";
        default: return "LOCAL_UNKNOWN";
    }
}

static const char *gateway_symbol(PredicateValue unreachable)
{
    switch (unreachable) {
        case PRED_TRUE: return "GATEWAY_DOWN";
        case PRED_FALSE: return "GATEWAY_UP";
        case PRED_CONFLICT: return "GATEWAY_CONFLICT";
        default: return "GATEWAY_UNKNOWN";
    }
}

static SymbolPath make_path(const FactStore *facts)
{
    SymbolPath path = {0};
    PredicateValue power = predicate_value(facts, FACT_DEVICE_HAS_POWER);
    path.symbols[path.count++] = (char *)power_symbol(power);
    if (power != PRED_TRUE) return path;

    PredicateValue network = predicate_value(facts, FACT_NETWORK_UNREACHABLE);
    path.symbols[path.count++] = (char *)network_symbol(network);
    if (network != PRED_TRUE) return path;

    PredicateValue local = predicate_value(facts, FACT_LOCAL_INTERFACE_ACTIVE);
    path.symbols[path.count++] = (char *)local_symbol(local);
    if (local != PRED_TRUE) return path;

    PredicateValue gateway = predicate_value(facts, FACT_GATEWAY_UNREACHABLE);
    path.symbols[path.count++] = (char *)gateway_symbol(gateway);
    return path;
}

static bool load_machine(const char *filepath, horug *machine, long *definition_bytes)
{
    FILE *file = fopen(filepath, "rb");
    if (!file) return false;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return false; }
    long end = ftell(file);
    if (end < 0 || fseek(file, 0, SEEK_SET) != 0) { fclose(file); return false; }
    char *buffer = malloc((size_t)end + 1);
    if (!buffer) { fclose(file); return false; }
    size_t got = fread(buffer, 1, (size_t)end, file);
    bool read_ok = got == (size_t)end && ferror(file) == 0;
    fclose(file);
    if (!read_ok) { free(buffer); return false; }
    if (definition_bytes) *definition_bytes = end;
    buffer[end] = '\0';
    int status = horug_byte_proc(machine, (char *)filepath, buffer, false);
    free(buffer);
    return machine->states != NULL && machine->total_states > 0 &&
           machine->start_state >= 0 && (status == 0 || status == 1);
}

static const char *route_with_horug(horug machine, const SymbolPath *path,
                                    char *runtime_trace, size_t trace_capacity)
{
    horug_log_ll log = {.head = NULL, .tail = NULL, .total_nodes = 0};
    horug_state *state = horug_str_test(machine, (char **)path->symbols,
                                        path->count, &log, false);
    const char *name = (state && state->type[ACCEPT_STATE]) ? state->name : NULL;
    static char final_name[64];
    if (name) snprintf(final_name, sizeof(final_name), "%s", name);
    else final_name[0] = '\0';
    if (runtime_trace && trace_capacity > 0) {
        runtime_trace[0] = '\0';
        size_t used = 0;
        for (horug_log_node *node = log.head; node; node = node->next) {
            if (node->sym && node->trans_state && used < trace_capacity) {
                int n = snprintf(runtime_trace + used, trace_capacity - used,
                                 "  %s --[%s]--> %s\n", node->cur_state,
                                 node->sym, node->trans_state);
                if (n > 0) {
                    size_t added = (size_t)n;
                    used += added < trace_capacity - used
                        ? added : trace_capacity - used - 1;
                }
            }
        }
    }
    horug_log_clean(&log, false);
    return final_name[0] ? final_name : NULL;
}

/* Conventional C control engine using the same explicit predicate semantics. */
static const char *route_with_c(const FactStore *facts)
{
    PredicateValue power = predicate_value(facts, FACT_DEVICE_HAS_POWER);
    if (power == PRED_CONFLICT) return "CONFLICT";
    if (power == PRED_UNKNOWN) return "INCOMPLETE";
    if (power == PRED_FALSE) return "NO_POWER";

    PredicateValue network = predicate_value(facts, FACT_NETWORK_UNREACHABLE);
    if (network == PRED_CONFLICT) return "CONFLICT";
    if (network == PRED_UNKNOWN) return "INCOMPLETE";
    if (network == PRED_FALSE) return "HEALTHY";

    PredicateValue local = predicate_value(facts, FACT_LOCAL_INTERFACE_ACTIVE);
    if (local == PRED_CONFLICT) return "CONFLICT";
    if (local == PRED_UNKNOWN) return "INCOMPLETE";
    if (local == PRED_FALSE) return "LOCAL_FAILURE";

    PredicateValue gateway = predicate_value(facts, FACT_GATEWAY_UNREACHABLE);
    if (gateway == PRED_CONFLICT) return "CONFLICT";
    if (gateway == PRED_UNKNOWN) return "INCOMPLETE";
    return gateway == PRED_TRUE ? "CONFIG_FAILURE" : "UPSTREAM_FAILURE";
}

static void set_case(FactStore *facts, const char *name)
{
    if (strcmp(name, "missing") == 0) {
        observe(facts, FACT_DEVICE_HAS_POWER, PRED_TRUE);
        observe(facts, FACT_NETWORK_UNREACHABLE, PRED_TRUE);
        observe(facts, FACT_LOCAL_INTERFACE_ACTIVE, PRED_TRUE);
        return;
    }
    if (strcmp(name, "contradictory") == 0) {
        observe(facts, FACT_DEVICE_HAS_POWER, PRED_TRUE);
        observe(facts, FACT_NETWORK_UNREACHABLE, PRED_TRUE);
        observe(facts, FACT_LOCAL_INTERFACE_ACTIVE, PRED_TRUE);
        observe(facts, FACT_GATEWAY_UNREACHABLE, PRED_CONFLICT);
        return;
    }

    if (strcmp(name, "no-power") == 0) {
        observe(facts, FACT_DEVICE_HAS_POWER, PRED_FALSE);
        return;
    }
    observe(facts, FACT_DEVICE_HAS_POWER, PRED_TRUE);
    if (strcmp(name, "healthy") == 0) {
        observe(facts, FACT_NETWORK_UNREACHABLE, PRED_FALSE);
    } else {
        observe(facts, FACT_NETWORK_UNREACHABLE, PRED_TRUE);
        if (strcmp(name, "local-failure") == 0) {
            observe(facts, FACT_LOCAL_INTERFACE_ACTIVE, PRED_FALSE);
        } else {
            observe(facts, FACT_LOCAL_INTERFACE_ACTIVE, PRED_TRUE);
            if (strcmp(name, "upstream") == 0)
                observe(facts, FACT_GATEWAY_UNREACHABLE, PRED_FALSE);
            else
                observe(facts, FACT_GATEWAY_UNREACHABLE, PRED_TRUE);
        }
    }
}

static bool expected_case(const char *name, const char *route, const Inference *inference)
{
    const char *expected_route = "CONFIG_FAILURE";
    const char *expected_conclusion = "potential_network_configuration_failure";
    if (strcmp(name, "missing") == 0) { expected_route = "INCOMPLETE"; expected_conclusion = ""; }
    else if (strcmp(name, "contradictory") == 0) { expected_route = "CONFLICT"; expected_conclusion = ""; }
    else if (strcmp(name, "no-power") == 0) { expected_route = "NO_POWER"; expected_conclusion = "device_power_failure"; }
    else if (strcmp(name, "healthy") == 0) { expected_route = "HEALTHY"; expected_conclusion = "network_path_operational"; }
    else if (strcmp(name, "local-failure") == 0) { expected_route = "LOCAL_FAILURE"; expected_conclusion = "local_interface_failure"; }
    else if (strcmp(name, "upstream") == 0) { expected_route = "UPSTREAM_FAILURE"; expected_conclusion = "upstream_service_failure"; }
    return route && strcmp(route, expected_route) == 0 &&
           strcmp(inference->conclusion, expected_conclusion) == 0;
}

static double seconds_since(struct timespec start, struct timespec finish)
{
    return (double)(finish.tv_sec - start.tv_sec) +
           (double)(finish.tv_nsec - start.tv_nsec) / 1000000000.0;
}

static int run(const char *definition, const char *case_name, bool check_determinism)
{
    FactStore facts = {0};
    set_case(&facts, case_name);
    horug machine = {.start_state = -1, .total_states = 0, .states = NULL};
    long definition_bytes = 0;
    if (!load_machine(definition, &machine, &definition_bytes)) {
        fprintf(stderr, "Could not load HORUG definition: %s\n", definition);
        horug_erase(&machine, false);
        return 2;
    }

    SymbolPath path = make_path(&facts);
    char horug_trace[512];
    const char *horug_route = route_with_horug(machine, &path,
                                               horug_trace, sizeof(horug_trace));
    char route_copy[64] = {0};
    if (horug_route) snprintf(route_copy, sizeof(route_copy), "%s", horug_route);
    const char *c_route = route_with_c(&facts);
    Inference inference = infer(&facts);
    if (!horug_route || strcmp(horug_route, c_route) != 0 ||
        !expected_case(case_name, horug_route, &inference)) {
        fprintf(stderr, "Route or conclusion mismatch (HORUG=%s, C=%s, conclusion=%s)\n",
                horug_route ? horug_route : "<rejected>", c_route,
                inference.conclusion[0] ? inference.conclusion : "none");
        horug_erase(&machine, false);
        return 1;
    }

    if (check_determinism) {
        Inference repeated = infer(&facts);
        char repeated_horug_trace[512];
        const char *repeated_route = route_with_horug(machine, &path,
            repeated_horug_trace, sizeof(repeated_horug_trace));
        if (!repeated_route || strcmp(route_copy, repeated_route) != 0 ||
            strcmp(horug_trace, repeated_horug_trace) != 0 ||
            strcmp(inference.explanation.text, repeated.explanation.text) != 0) {
            fprintf(stderr, "Determinism check failed.\n");
            horug_erase(&machine, false);
            return 1;
        }
    }

    printf("Device diagnostics · case: %s\n", case_name);
    printf("HORUG runtime trace:\n%s", horug_trace);
    printf("C reference route: %s\n", c_route);
    printf("HORUG rule definition: %ld bytes.\n", definition_bytes);
    printf("Inference trace:\n%s", inference.explanation.text);
    printf("Conclusion: %s\n", inference.conclusion[0] ? inference.conclusion : "none (insufficient or contradictory facts)");
    if (check_determinism) printf("Determinism check: identical route and inference trace.\n");

    /* Compare the controller cost with the equivalent handwritten C branch path. */
    struct timespec begin, end;
    volatile int sink = 0;
    clock_gettime(CLOCK_MONOTONIC, &begin);
    for (int i = 0; i < BENCHMARK_RUNS; ++i)
        sink += route_with_horug(machine, &path, NULL, 0) != NULL;
    clock_gettime(CLOCK_MONOTONIC, &end);
    double horug_ns = seconds_since(begin, end) * 1e9 / BENCHMARK_RUNS;
    clock_gettime(CLOCK_MONOTONIC, &begin);
    for (int i = 0; i < BENCHMARK_RUNS; ++i)
        sink += route_with_c(&facts) != NULL;
    clock_gettime(CLOCK_MONOTONIC, &end);
    double c_ns = seconds_since(begin, end) * 1e9 / BENCHMARK_RUNS;
    printf("Controller benchmark (%d runs, this machine): HORUG %.0f ns/run; C %.0f ns/run.\n",
           BENCHMARK_RUNS, horug_ns, c_ns);
    (void)sink;

    horug_erase(&machine, false);
    return 0;
}

int main(int argc, char **argv)
{
    const char *case_name = "configuration-failure";
    bool check_determinism = false;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--case") == 0 && i + 1 < argc) {
            case_name = argv[++i];
        } else if (strcmp(argv[i], "--check-determinism") == 0) {
            check_determinism = true;
        } else {
            fprintf(stderr, "Usage: %s [--case configuration-failure|missing|contradictory|no-power|healthy|local-failure|upstream] [--check-determinism]\n", argv[0]);
            return 2;
        }
    }
    const char *known[] = {"configuration-failure", "missing", "contradictory",
                           "no-power", "healthy", "local-failure", "upstream"};
    bool valid = false;
    for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); ++i)
        valid |= strcmp(case_name, known[i]) == 0;
    if (!valid) {
        fprintf(stderr, "Unknown case: %s\n", case_name);
        return 2;
    }
    return run(HORUG_DEFINITION_PATH, case_name, check_determinism);
}
