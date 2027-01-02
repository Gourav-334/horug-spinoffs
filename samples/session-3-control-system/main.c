#include "horug/horug_erase.h"
#include "horug/horug_engine/horug_byte_proc.h"
#include "horug_sequence.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_EVENTS 128
#define TRACE_CAPACITY 8192

typedef enum {
    IDLE, INITIALIZING, READY, RUNNING, PAUSED, FAULT, RECOVERY, SHUTDOWN,
    STATE_INVALID
} ControlState;

typedef struct {
    char events[MAX_EVENTS][32];
    size_t count;
    ControlState state;
    char trace[TRACE_CAPACITY];
    size_t trace_used;
} Controller;

static const char *state_name(ControlState state)
{
    static const char *names[] = {
        "IDLE", "INITIALIZING", "READY", "RUNNING",
        "PAUSED", "FAULT", "RECOVERY", "SHUTDOWN", "INVALID"
    };
    return names[state];
}

static ControlState state_from_name(const char *name)
{
    for (int i = 0; i < STATE_INVALID; ++i)
        if (strcmp(name, state_name((ControlState)i)) == 0) return (ControlState)i;
    return STATE_INVALID;
}

static bool is_event(const char *event)
{
    static const char *events[] = {
        "START", "INITIALIZATION_COMPLETE", "RUN", "PAUSE", "RESUME",
        "FAULT_DETECTED", "RESET", "STOP"
    };
    for (size_t i = 0; i < sizeof(events) / sizeof(events[0]); ++i)
        if (strcmp(event, events[i]) == 0) return true;
    return false;
}

static const char *transition_action(const char *event)
{
    if (strcmp(event, "START") == 0) return "begin simulated initialization";
    if (strcmp(event, "INITIALIZATION_COMPLETE") == 0) return "enable simulated control checks";
    if (strcmp(event, "RUN") == 0) return "simulate actuator enable";
    if (strcmp(event, "PAUSE") == 0) return "hold the simulated process";
    if (strcmp(event, "RESUME") == 0) return "resume the simulated process";
    if (strcmp(event, "FAULT_DETECTED") == 0) return "latch simulated alarm and hold outputs";
    if (strcmp(event, "RESET") == 0) return "begin simulated recovery checks";
    if (strcmp(event, "STOP") == 0) return "disable simulated outputs";
    return "no action";
}

static const char *state_action(ControlState state)
{
    switch (state) {
        case INITIALIZING: return "record initialization in progress";
        case READY: return "record ready status";
        case RUNNING: return "record running status";
        case PAUSED: return "record paused status";
        case FAULT: return "record fault status";
        case RECOVERY: return "record recovery status";
        case SHUTDOWN: return "record shutdown status";
        case IDLE: return "record idle status";
        default: return "invalid state";
    }
}

static bool c_step(ControlState *state, const char *event)
{
    switch (*state) {
        case IDLE:
            if (strcmp(event, "START") == 0) *state = INITIALIZING;
            else return false;
            break;
        case INITIALIZING:
            if (strcmp(event, "INITIALIZATION_COMPLETE") == 0) *state = READY;
            else if (strcmp(event, "FAULT_DETECTED") == 0) *state = FAULT;
            else if (strcmp(event, "STOP") == 0) *state = SHUTDOWN;
            else return false;
            break;
        case READY:
            if (strcmp(event, "RUN") == 0) *state = RUNNING;
            else if (strcmp(event, "FAULT_DETECTED") == 0) *state = FAULT;
            else if (strcmp(event, "STOP") == 0) *state = SHUTDOWN;
            else return false;
            break;
        case RUNNING:
            if (strcmp(event, "PAUSE") == 0) *state = PAUSED;
            else if (strcmp(event, "FAULT_DETECTED") == 0) *state = FAULT;
            else if (strcmp(event, "STOP") == 0) *state = SHUTDOWN;
            else return false;
            break;
        case PAUSED:
            if (strcmp(event, "RESUME") == 0) *state = RUNNING;
            else if (strcmp(event, "FAULT_DETECTED") == 0) *state = FAULT;
            else if (strcmp(event, "STOP") == 0) *state = SHUTDOWN;
            else return false;
            break;
        case FAULT:
            if (strcmp(event, "RESET") == 0) *state = RECOVERY;
            else if (strcmp(event, "STOP") == 0) *state = SHUTDOWN;
            else return false;
            break;
        case RECOVERY:
            if (strcmp(event, "INITIALIZATION_COMPLETE") == 0) *state = READY;
            else if (strcmp(event, "FAULT_DETECTED") == 0) *state = FAULT;
            else if (strcmp(event, "STOP") == 0) *state = SHUTDOWN;
            else return false;
            break;
        case SHUTDOWN:
        default:
            return false;
    }
    return true;
}

static bool c_replay(const char *const events[], size_t count, ControlState *state)
{
    *state = IDLE;
    for (size_t i = 0; i < count; ++i)
        if (!c_step(state, events[i])) return false;
    return true;
}

static bool load_machine(const char *path, horug *machine)
{
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return false; }
    long size = ftell(file);
    if (size < 0 || fseek(file, 0, SEEK_SET) != 0) { fclose(file); return false; }
    char *text = malloc((size_t)size + 1);
    if (!text) { fclose(file); return false; }
    size_t read_count = fread(text, 1, (size_t)size, file);
    bool read_ok = read_count == (size_t)size && ferror(file) == 0;
    fclose(file);
    if (!read_ok) { free(text); return false; }
    text[size] = '\0';
    int status = horug_byte_proc(machine, (char *)path, text, false);
    free(text);
    return machine->states && machine->total_states > 0 &&
           machine->start_state >= 0 && (status == 0 || status == 1);
}

static void controller_init(Controller *controller)
{
    memset(controller, 0, sizeof(*controller));
    controller->state = IDLE;
    snprintf(controller->trace, sizeof(controller->trace), "IDLE (initial state)\n");
    controller->trace_used = strlen(controller->trace);
}

static void append_controller_trace(Controller *controller, const char *from,
                                    const char *event, const char *to)
{
    if (controller->trace_used >= sizeof(controller->trace)) return;
    int n = snprintf(controller->trace + controller->trace_used,
                     sizeof(controller->trace) - controller->trace_used,
                     "%s --[%s]--> %s\n", from, event, to);
    if (n > 0) {
        size_t added = (size_t)n;
        controller->trace_used += added < sizeof(controller->trace) - controller->trace_used
            ? added : sizeof(controller->trace) - controller->trace_used - 1;
    }
}

static bool controller_event(Controller *controller, horug machine,
                             const char *event, bool quiet)
{
    if (!is_event(event) || controller->count >= MAX_EVENTS) {
        if (!quiet) printf("REJECTED %s: unknown event or event history limit reached; state remains %s.\n",
                           event, state_name(controller->state));
        return false;
    }

    const char *candidate[MAX_EVENTS];
    for (size_t i = 0; i < controller->count; ++i) candidate[i] = controller->events[i];
    candidate[controller->count] = event;
    char replay_trace[TRACE_CAPACITY];
    char replay_state[HORUG_SEQUENCE_STATE_CAPACITY];
    bool horug_ok = horug_sequence_replay(machine, candidate, controller->count + 1,
        replay_state, sizeof(replay_state), replay_trace, sizeof(replay_trace));
    ControlState horug_state = state_from_name(replay_state);
    if (!horug_ok) {
        if (!quiet) printf("REJECTED %s: illegal transition from %s; state remains %s.\n",
                           event, state_name(controller->state), state_name(controller->state));
        return false;
    }

    ControlState previous = controller->state;
    snprintf(controller->events[controller->count],
             sizeof(controller->events[controller->count]), "%s", event);
    ++controller->count;
    controller->state = horug_state;
    append_controller_trace(controller, state_name(previous), event, state_name(horug_state));
    if (!quiet) {
        printf("HORUG: %s --[%s]--> %s\n", state_name(previous), event, state_name(horug_state));
        printf("Transition action: %s.\n", transition_action(event));
        printf("State action: %s.\n", state_action(horug_state));
        printf("Status: %s (%zu accepted events).\n", state_name(controller->state), controller->count);
    }
    return true;
}

static bool play_sequence(horug machine, const char *const events[], size_t count,
                          ControlState expected, size_t expected_accepted, bool quiet,
                          Controller *final_controller)
{
    Controller controller;
    controller_init(&controller);
    size_t accepted = 0;
    for (size_t i = 0; i < count; ++i)
        if (controller_event(&controller, machine, events[i], quiet)) ++accepted;
    const char *accepted_events[MAX_EVENTS];
    for (size_t i = 0; i < controller.count; ++i)
        accepted_events[i] = controller.events[i];
    ControlState c_reference = IDLE;
    bool c_ok = c_replay(accepted_events, controller.count, &c_reference);
    bool okay = controller.state == expected && accepted == expected_accepted &&
                c_ok && c_reference == controller.state;
    if (final_controller) *final_controller = controller;
    return okay;
}

typedef struct {
    const char *name;
    const char *const *events;
    size_t count;
    ControlState expected;
    size_t accepted;
} TestSequence;

#define SEQ(name_, expected_, ...) \
    {name_, (const char *const[]){__VA_ARGS__}, \
     sizeof((const char *const[]){__VA_ARGS__}) / sizeof(const char *), expected_, \
     sizeof((const char *const[]){__VA_ARGS__}) / sizeof(const char *)}

static const TestSequence legal_sequences[] = {
    SEQ("IDLE to INITIALIZING", INITIALIZING, "START"),
    SEQ("INITIALIZING to READY", READY, "START", "INITIALIZATION_COMPLETE"),
    SEQ("INITIALIZING to FAULT", FAULT, "START", "FAULT_DETECTED"),
    SEQ("INITIALIZING to SHUTDOWN", SHUTDOWN, "START", "STOP"),
    SEQ("READY to RUNNING", RUNNING, "START", "INITIALIZATION_COMPLETE", "RUN"),
    SEQ("READY to FAULT", FAULT, "START", "INITIALIZATION_COMPLETE", "FAULT_DETECTED"),
    SEQ("READY to SHUTDOWN", SHUTDOWN, "START", "INITIALIZATION_COMPLETE", "STOP"),
    SEQ("RUNNING to PAUSED", PAUSED, "START", "INITIALIZATION_COMPLETE", "RUN", "PAUSE"),
    SEQ("RUNNING to FAULT", FAULT, "START", "INITIALIZATION_COMPLETE", "RUN", "FAULT_DETECTED"),
    SEQ("RUNNING to SHUTDOWN", SHUTDOWN, "START", "INITIALIZATION_COMPLETE", "RUN", "STOP"),
    SEQ("PAUSED to RUNNING", RUNNING, "START", "INITIALIZATION_COMPLETE", "RUN", "PAUSE", "RESUME"),
    SEQ("PAUSED to FAULT", FAULT, "START", "INITIALIZATION_COMPLETE", "RUN", "PAUSE", "FAULT_DETECTED"),
    SEQ("PAUSED to SHUTDOWN", SHUTDOWN, "START", "INITIALIZATION_COMPLETE", "RUN", "PAUSE", "STOP"),
    SEQ("FAULT to RECOVERY", RECOVERY, "START", "FAULT_DETECTED", "RESET"),
    SEQ("FAULT to SHUTDOWN", SHUTDOWN, "START", "FAULT_DETECTED", "STOP"),
    SEQ("RECOVERY to READY", READY, "START", "FAULT_DETECTED", "RESET", "INITIALIZATION_COMPLETE"),
    SEQ("RECOVERY to FAULT", FAULT, "START", "FAULT_DETECTED", "RESET", "FAULT_DETECTED"),
    SEQ("RECOVERY to SHUTDOWN", SHUTDOWN, "START", "FAULT_DETECTED", "RESET", "STOP")
};

static int self_test(horug machine)
{
    int failures = 0;
    for (size_t i = 0; i < sizeof(legal_sequences) / sizeof(legal_sequences[0]); ++i) {
        const TestSequence *test = &legal_sequences[i];
        bool okay = play_sequence(machine, test->events, test->count,
                                  test->expected, test->accepted, true, NULL);
        printf("%s %s\n", okay ? "PASS" : "FAIL", test->name);
        failures += !okay;
    }
    const char *illegal[] = {"RUN"};
    bool illegal_ok = play_sequence(machine, illegal, 1, IDLE, 0, true, NULL);
    printf("%s invalid event rejected without changing IDLE\n", illegal_ok ? "PASS" : "FAIL");
    failures += !illegal_ok;
    const char *after_shutdown[] = {"START", "STOP", "RUN"};
    bool shutdown_ok = play_sequence(machine, after_shutdown, 3, SHUTDOWN, 2, true, NULL);
    printf("%s events after SHUTDOWN rejected\n", shutdown_ok ? "PASS" : "FAIL");
    failures += !shutdown_ok;
    const char *before_restart[] = {"START", "INITIALIZATION_COMPLETE", "RUN"};
    Controller restarted;
    bool restart_ok = play_sequence(machine, before_restart, 3, RUNNING, 3,
                                    true, &restarted);
    if (restart_ok) controller_init(&restarted);
    restart_ok = restart_ok && restarted.state == IDLE && restarted.count == 0;
    printf("%s restart clears history and returns to IDLE\n", restart_ok ? "PASS" : "FAIL");
    failures += !restart_ok;
    return failures == 0 ? 0 : 1;
}

static int determinism_test(horug machine)
{
    const char *events[] = {"START", "INITIALIZATION_COMPLETE", "RUN",
                            "FAULT_DETECTED", "RESET", "INITIALIZATION_COMPLETE"};
    Controller first, second;
    bool a = play_sequence(machine, events, sizeof(events) / sizeof(events[0]),
                           READY, sizeof(events) / sizeof(events[0]), true, &first);
    bool b = play_sequence(machine, events, sizeof(events) / sizeof(events[0]),
                           READY, sizeof(events) / sizeof(events[0]), true, &second);
    bool same = a && b && first.state == second.state &&
                strcmp(first.trace, second.trace) == 0 && first.count == second.count;
    puts(same ? "PASS repeated event sequence has identical state and trace"
              : "FAIL repeated event sequence differs");
    return same ? 0 : 1;
}

static void restart_controller(Controller *controller)
{
    controller_init(controller);
    puts("Controller restarted: history cleared; state is IDLE.");
}

static int interactive(horug machine)
{
    Controller controller;
    controller_init(&controller);
    puts("Simulated equipment controller. No equipment is connected.");
    puts("Events: START INITIALIZATION_COMPLETE RUN PAUSE RESUME FAULT_DETECTED RESET STOP");
    puts("Commands: RESTART QUIT");
    char line[128];
    for (;;) {
        printf("[%s] event> ", state_name(controller.state));
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) break;
        line[strcspn(line, "\r\n")] = '\0';
        if (strcmp(line, "QUIT") == 0) break;
        if (strcmp(line, "RESTART") == 0) { restart_controller(&controller); continue; }
        (void)controller_event(&controller, machine, line, false);
    }
    printf("Simulation ended in %s.\n", state_name(controller.state));
    return 0;
}

static int demo(horug machine)
{
    const char *events[] = {"START", "INITIALIZATION_COMPLETE", "RUN",
                            "FAULT_DETECTED", "RESET", "INITIALIZATION_COMPLETE"};
    Controller controller;
    if (!play_sequence(machine, events, sizeof(events) / sizeof(events[0]),
                       READY, sizeof(events) / sizeof(events[0]), false, &controller))
        return 1;
    printf("\nFinal execution log:\n%s", controller.trace);
    puts("This equipment controller is a simulation, not a certified safety controller.");
    return 0;
}

int main(int argc, char **argv)
{
    enum { MODE_DEMO, MODE_INTERACTIVE, MODE_SELF_TEST, MODE_DETERMINISM } mode = MODE_DEMO;
    if (argc == 2 && strcmp(argv[1], "--interactive") == 0) mode = MODE_INTERACTIVE;
    else if (argc == 2 && strcmp(argv[1], "--self-test") == 0) mode = MODE_SELF_TEST;
    else if (argc == 2 && strcmp(argv[1], "--determinism-test") == 0) mode = MODE_DETERMINISM;
    else if (argc != 1) {
        fprintf(stderr, "Usage: %s [--interactive|--self-test|--determinism-test]\n", argv[0]);
        return 2;
    }

    horug machine = {.start_state = -1, .total_states = 0, .states = NULL};
    if (!load_machine(HORUG_DEFINITION_PATH, &machine)) {
        fprintf(stderr, "Could not load controller definition: %s\n", HORUG_DEFINITION_PATH);
        horug_erase(&machine, false);
        return 2;
    }
    int result = mode == MODE_INTERACTIVE ? interactive(machine)
        : mode == MODE_SELF_TEST ? self_test(machine)
        : mode == MODE_DETERMINISM ? determinism_test(machine)
        : demo(machine);
    horug_erase(&machine, false);
    return result;
}
