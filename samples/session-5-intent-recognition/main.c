#define _POSIX_C_SOURCE 200809L

#include "horug/horug_erase.h"
#include "horug/horug_engine/horug_byte_proc.h"
#include "horug_sequence.h"
#include "nlp.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_WORDS 64
#define MAX_SYMBOLS 4
#define PARAMETER_CAPACITY 128
#define TRACE_CAPACITY 2048

typedef enum {
    OPEN_APPLICATION,
    GET_STATUS,
    START_SERVICE,
    STOP_SERVICE,
    RESTART_SERVICE,
    SEARCH,
    GET_HELP,
    UNKNOWN,
    INTENT_COUNT
} Intent;

typedef struct {
    char symbols[MAX_SYMBOLS][32];
    size_t count;
    Intent proposed;
    char parameter_name[32];
    char parameter_value[PARAMETER_CAPACITY];
    char reason[128];
    char normalization_note[128];
} CanonicalCommand;

typedef struct {
    Intent intent;
    bool accepted;
    char matched_rule[64];
    char parameter_name[32];
    char parameter_value[PARAMETER_CAPACITY];
    char reason[128];
    char trace[TRACE_CAPACITY];
    bool c_agrees;
} IntentResult;

typedef struct {
    const char *input;
    Intent expected;
    const char *kind;
} LabeledInput;

static const char *const intent_names[INTENT_COUNT] = {
    "OPEN_APPLICATION", "GET_STATUS", "START_SERVICE", "STOP_SERVICE",
    "RESTART_SERVICE", "SEARCH", "GET_HELP", "UNKNOWN"
};

static const LabeledInput dataset[] = {
    {"open browser", OPEN_APPLICATION, "supported"},
    {"please open the calculator", OPEN_APPLICATION, "paraphrase"},
    {"launch editor", OPEN_APPLICATION, "synonym"},
    {"show me the current status", GET_STATUS, "supported"},
    {"get status", GET_STATUS, "paraphrase"},
    {"what is the status", GET_STATUS, "paraphrase"},
    {"check status of database", GET_STATUS, "parameter"},
    {"start the service", START_SERVICE, "supported"},
    {"please start the service", START_SERVICE, "paraphrase"},
    {"could you start the service", START_SERVICE, "paraphrase"},
    {"start database", START_SERVICE, "parameter"},
    {"stop service", STOP_SERVICE, "supported"},
    {"please stop database", STOP_SERVICE, "paraphrase"},
    {"restart the database", RESTART_SERVICE, "supported"},
    {"could you restart the service", RESTART_SERVICE, "paraphrase"},
    {"search for crash logs", SEARCH, "supported"},
    {"find recent invoices", SEARCH, "synonym"},
    {"look up weather in Oslo", SEARCH, "synonym"},
    {"help", GET_HELP, "supported"},
    {"get help", GET_HELP, "paraphrase"},
    {"what can you do", GET_HELP, "paraphrase"},
    {"start browser", UNKNOWN, "ambiguous"},
    {"open service", UNKNOWN, "ambiguous"},
    {"start the service and stop the service", UNKNOWN, "conflicting"},
    {"open browser and search logs", UNKNOWN, "conflicting"},
    {"restart the service quickly", UNKNOWN, "unexpected parameter"},
    {"start service extra", UNKNOWN, "unexpected parameter"},
    {"please start the", UNKNOWN, "malformed"},
    {"launch", UNKNOWN, "malformed"},
    {"delete the database", UNKNOWN, "out of scope"},
    {"who won the game?", UNKNOWN, "out of scope"}
};

static const char *intent_name(Intent intent)
{
    return intent_names[intent];
}

static void json_string(const char *text)
{
    putchar('"');
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        if (*p == '"' || *p == '\\') { putchar('\\'); putchar(*p); }
        else if (*p == '\n') fputs("\\n", stdout);
        else if (*p == '\r') fputs("\\r", stdout);
        else if (*p == '\t') fputs("\\t", stdout);
        else if (*p < 0x20 || *p >= 0x80) printf("\\u%04x", *p);
        else putchar(*p);
    }
    putchar('"');
}

static bool load_machine(horug *machine)
{
    FILE *file = fopen(INTENT_HORG_PATH, "rb");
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
    int status = horug_byte_proc(machine, (char *)INTENT_HORG_PATH, text, false);
    free(text);
    return machine->states && machine->total_states > 0 &&
           machine->start_state >= 0 && (status == 0 || status == 1);
}

static void append_symbol(CanonicalCommand *command, const char *symbol)
{
    if (command->count >= MAX_SYMBOLS) return;
    snprintf(command->symbols[command->count++],
             sizeof(command->symbols[0]), "%s", symbol);
}

static void unsupported(CanonicalCommand *command, const char *reason)
{
    command->proposed = UNKNOWN;
    command->count = 0;
    command->parameter_name[0] = '\0';
    command->parameter_value[0] = '\0';
    snprintf(command->reason, sizeof(command->reason), "%s", reason);
    append_symbol(command, "UNSUPPORTED");
}

static bool is_one_of(const char *word, const char *const values[], size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (strcmp(word, values[i]) == 0) return true;
    return false;
}

static size_t strip_polite_prefix(char **words, size_t count)
{
    size_t at = 0;
    bool changed = true;
    while (changed && at < count) {
        changed = false;
        if (strcmp(words[at], "please") == 0 || strcmp(words[at], "kindly") == 0) {
            ++at; changed = true;
        } else if (at + 1 < count &&
                   (strcmp(words[at], "could") == 0 || strcmp(words[at], "can") == 0 ||
                    strcmp(words[at], "would") == 0) && strcmp(words[at + 1], "you") == 0) {
            at += 2; changed = true;
        }
    }
    return at;
}

static bool has_conflicting_actions(char **words, size_t begin, size_t count)
{
    bool has_and = false;
    size_t actions = 0;
    static const char *const verbs[] = {
        "open", "launch", "show", "get", "check", "start", "stop", "restart",
        "search", "find", "lookup", "look", "help"
    };
    for (size_t i = begin; i < count; ++i) {
        if (strcmp(words[i], "and") == 0) has_and = true;
        if (is_one_of(words[i], verbs, sizeof(verbs) / sizeof(verbs[0]))) ++actions;
    }
    return has_and && actions > 1;
}

static bool known_application(const char *word)
{
    static const char *const apps[] = {"browser", "calculator", "editor", "settings"};
    return is_one_of(word, apps, sizeof(apps) / sizeof(apps[0]));
}

static bool known_service(const char *word)
{
    static const char *const services[] = {"database", "web", "cache", "service"};
    return is_one_of(word, services, sizeof(services) / sizeof(services[0]));
}

static void set_parameter(CanonicalCommand *command, const char *name,
                          const char *value)
{
    snprintf(command->parameter_name, sizeof(command->parameter_name), "%s", name);
    snprintf(command->parameter_value, sizeof(command->parameter_value), "%s", value);
}

static void join_words(char **words, size_t begin, size_t count,
                       char *output, size_t capacity)
{
    output[0] = '\0';
    for (size_t i = begin; i < count; ++i) {
        size_t used = strlen(output);
        if (used && used + 1 < capacity) strncat(output, " ", capacity - used - 1);
        used = strlen(output);
        if (used + 1 < capacity) strncat(output, words[i], capacity - used - 1);
    }
}

static void canonicalize(const char *input, CanonicalCommand *command)
{
    memset(command, 0, sizeof(*command));
    NlpDocument document;
    if (!nlp_analyze(input, &document)) {
        unsupported(command, document.error[0] ? document.error : "empty input");
        return;
    }

    char *words[MAX_WORDS];
    size_t count = 0;
    for (size_t i = 0; i < document.count; ++i) {
        NlpToken *token = &document.tokens[i];
        if (token->whitespace) continue;
        if (strcmp(token->category, "PUNCTUATION") == 0) {
            if (i + 1 == document.count &&
                (strcmp(token->normalized, ".") == 0 || strcmp(token->normalized, "?") == 0))
                continue;
            unsupported(command, "unsupported or misplaced punctuation");
            return;
        }
        if (count >= MAX_WORDS) {
            unsupported(command, "too many command words");
            return;
        }
        words[count++] = token->normalized;
    }

    size_t at = strip_polite_prefix(words, count);
    if (at >= count) { unsupported(command, "no command after optional polite prefix"); return; }
    bool search_lead = strcmp(words[at], "search") == 0 || strcmp(words[at], "find") == 0 ||
        strcmp(words[at], "lookup") == 0 ||
        (strcmp(words[at], "look") == 0 && at + 1 < count && strcmp(words[at + 1], "up") == 0);
    if (!search_lead && has_conflicting_actions(words, at, count)) {
        unsupported(command, "conflicting intent phrases");
        return;
    }

    const char *verb = words[at++];
    if (strcmp(verb, "what") == 0) {
        if (at + 2 < count && strcmp(words[at], "can") == 0 &&
            strcmp(words[at + 1], "you") == 0 && strcmp(words[at + 2], "do") == 0 &&
            at + 3 == count) {
            command->proposed = GET_HELP;
            append_symbol(command, "GET_HELP");
            snprintf(command->normalization_note, sizeof(command->normalization_note),
                     "mapped 'what can you do' to help");
            return;
        }
        if (at < count && strcmp(words[at++], "is") == 0) {
            if (at < count && strcmp(words[at], "the") == 0) ++at;
            if (at < count && strcmp(words[at++], "status") == 0 && at == count) {
                command->proposed = GET_STATUS;
                append_symbol(command, "GET_STATUS");
                append_symbol(command, "DEFAULT_TARGET");
                set_parameter(command, "target", "system");
                snprintf(command->normalization_note, sizeof(command->normalization_note),
                         "mapped status question to GET_STATUS");
                return;
            }
        }
        unsupported(command, "unsupported question form");
        return;
    }

    static const char *const search_verbs[] = {"search", "find", "lookup", "look"};
    if (is_one_of(verb, search_verbs, sizeof(search_verbs) / sizeof(search_verbs[0]))) {
        if (at < count && (strcmp(words[at], "for") == 0 || strcmp(words[at], "up") == 0)) ++at;
        if (at >= count) { unsupported(command, "search requires a query"); return; }
        if (strcmp(verb, "lookup") == 0 && at < count && strcmp(words[at], "for") == 0) ++at;
        if (at >= count) { unsupported(command, "search requires a query"); return; }
        command->proposed = SEARCH;
        append_symbol(command, "SEARCH");
        append_symbol(command, "QUERY_PARAMETER");
        set_parameter(command, "query", "");
        join_words(words, at, count, command->parameter_value,
                   sizeof(command->parameter_value));
        snprintf(command->normalization_note, sizeof(command->normalization_note),
                 "mapped search/find/lookup/look-up synonym and retained query text");
        return;
    }

    if (strcmp(verb, "help") == 0 ||
        ((strcmp(verb, "get") == 0 || strcmp(verb, "show") == 0) &&
         at < count && strcmp(words[at], "help") == 0)) {
        if (strcmp(verb, "help") != 0) ++at;
        if (at < count && strcmp(words[at], "me") == 0) ++at;
        if (at == count) {
            command->proposed = GET_HELP;
            append_symbol(command, "GET_HELP");
            snprintf(command->normalization_note, sizeof(command->normalization_note),
                     "mapped help phrase to GET_HELP");
            return;
        }
        unsupported(command, "unexpected help parameter");
        return;
    }

    if (strcmp(verb, "open") == 0 || strcmp(verb, "launch") == 0) {
        if (at < count && strcmp(words[at], "the") == 0) ++at;
        if (at < count && (strcmp(words[at], "app") == 0 ||
                           strcmp(words[at], "application") == 0)) ++at;
        if (at >= count) { unsupported(command, "application name is missing"); return; }
        if (at + 1 != count) { unsupported(command, "unexpected application parameters"); return; }
        if (!known_application(words[at])) {
            unsupported(command, "ambiguous or unsupported application name");
            return;
        }
        command->proposed = OPEN_APPLICATION;
        append_symbol(command, "OPEN_APPLICATION");
        append_symbol(command, "APPLICATION_PARAMETER");
        set_parameter(command, "application", words[at]);
        snprintf(command->normalization_note, sizeof(command->normalization_note),
                 "mapped open/launch synonym and extracted application");
        return;
    }

    if (strcmp(verb, "start") == 0 || strcmp(verb, "stop") == 0 ||
        strcmp(verb, "restart") == 0) {
        if (at < count && strcmp(words[at], "the") == 0) ++at;
        if (at >= count) { unsupported(command, "service target is missing"); return; }
        if (at + 1 != count) { unsupported(command, "unexpected service parameters"); return; }
        if (known_application(words[at])) {
            unsupported(command, "ambiguous target: use open/launch for applications");
            return;
        }
        if (!known_service(words[at])) {
            unsupported(command, "unsupported service target");
            return;
        }
        if (strcmp(verb, "start") == 0) command->proposed = START_SERVICE;
        else if (strcmp(verb, "stop") == 0) command->proposed = STOP_SERVICE;
        else command->proposed = RESTART_SERVICE;
        append_symbol(command, intent_name(command->proposed));
        if (strcmp(words[at], "service") == 0) {
            append_symbol(command, "DEFAULT_SERVICE");
            set_parameter(command, "service", "default");
        } else {
            append_symbol(command, "SERVICE_PARAMETER");
            set_parameter(command, "service", words[at]);
        }
        snprintf(command->normalization_note, sizeof(command->normalization_note),
                 "mapped service verb and extracted service target");
        return;
    }

    if (strcmp(verb, "status") == 0 || strcmp(verb, "show") == 0 ||
        strcmp(verb, "get") == 0 || strcmp(verb, "check") == 0) {
        if (strcmp(verb, "status") != 0 && at < count && strcmp(words[at], "me") == 0) ++at;
        while (at < count && (strcmp(words[at], "the") == 0 ||
                              strcmp(words[at], "current") == 0 ||
                              strcmp(words[at], "now") == 0)) ++at;
        if (at < count && strcmp(words[at], "status") == 0) ++at;
        else if (strcmp(verb, "status") != 0) {
            unsupported(command, "status phrase must include status");
            return;
        }
        const char *target = "system";
        if (at < count && strcmp(words[at], "of") == 0) ++at;
        if (at < count && known_service(words[at])) target = words[at++];
        if (at != count) { unsupported(command, "unexpected status parameter"); return; }
        command->proposed = GET_STATUS;
        append_symbol(command, "GET_STATUS");
        append_symbol(command, strcmp(target, "system") == 0 ? "DEFAULT_TARGET" : "SERVICE_PARAMETER");
        set_parameter(command, "target", target);
        snprintf(command->normalization_note, sizeof(command->normalization_note),
                 "mapped status synonym and optional target");
        return;
    }

    unsupported(command, "unsupported command or intent");
}

static Intent c_pattern_match(const CanonicalCommand *command)
{
    if (command->count == 1 && strcmp(command->symbols[0], "GET_HELP") == 0) return GET_HELP;
    if (command->count != 2) return UNKNOWN;
    const char *verb = command->symbols[0];
    const char *target = command->symbols[1];
    if (strcmp(verb, "OPEN_APPLICATION") == 0 && strcmp(target, "APPLICATION_PARAMETER") == 0)
        return OPEN_APPLICATION;
    if (strcmp(verb, "GET_STATUS") == 0 &&
        (strcmp(target, "DEFAULT_TARGET") == 0 || strcmp(target, "SERVICE_PARAMETER") == 0))
        return GET_STATUS;
    if (strcmp(verb, "START_SERVICE") == 0 &&
        (strcmp(target, "DEFAULT_SERVICE") == 0 || strcmp(target, "SERVICE_PARAMETER") == 0))
        return START_SERVICE;
    if (strcmp(verb, "STOP_SERVICE") == 0 &&
        (strcmp(target, "DEFAULT_SERVICE") == 0 || strcmp(target, "SERVICE_PARAMETER") == 0))
        return STOP_SERVICE;
    if (strcmp(verb, "RESTART_SERVICE") == 0 &&
        (strcmp(target, "DEFAULT_SERVICE") == 0 || strcmp(target, "SERVICE_PARAMETER") == 0))
        return RESTART_SERVICE;
    if (strcmp(verb, "SEARCH") == 0 && strcmp(target, "QUERY_PARAMETER") == 0)
        return SEARCH;
    if (command->count == 1 && strcmp(verb, "UNSUPPORTED") == 0) return UNKNOWN;
    return UNKNOWN;
}

static Intent intent_from_state(const char *state)
{
    if (strcmp(state, "OPEN_DONE") == 0) return OPEN_APPLICATION;
    if (strcmp(state, "STATUS_DONE") == 0) return GET_STATUS;
    if (strcmp(state, "START_DONE") == 0) return START_SERVICE;
    if (strcmp(state, "STOP_DONE") == 0) return STOP_SERVICE;
    if (strcmp(state, "RESTART_DONE") == 0) return RESTART_SERVICE;
    if (strcmp(state, "SEARCH_DONE") == 0) return SEARCH;
    if (strcmp(state, "GET_HELP_DONE") == 0) return GET_HELP;
    return UNKNOWN;
}

static bool recognize(horug machine, const char *input, IntentResult *result)
{
    memset(result, 0, sizeof(*result));
    CanonicalCommand command;
    canonicalize(input, &command);
    char *symbols[MAX_SYMBOLS];
    for (size_t i = 0; i < command.count; ++i) symbols[i] = command.symbols[i];
    char final_state[HORUG_SEQUENCE_STATE_CAPACITY];
    char runtime_trace[HORUG_SEQUENCE_TRACE_CAPACITY];
    bool routed = horug_sequence_replay(machine, (const char *const *)symbols,
        command.count, final_state, sizeof(final_state),
        runtime_trace, sizeof(runtime_trace));
    result->intent = routed ? intent_from_state(final_state) : UNKNOWN;
    result->accepted = result->intent != UNKNOWN;
    snprintf(result->matched_rule, sizeof(result->matched_rule), "%s",
             routed ? final_state : "NO_COMPLETE_HORUG_PATH");
    snprintf(result->parameter_name, sizeof(result->parameter_name), "%s",
             command.parameter_name);
    snprintf(result->parameter_value, sizeof(result->parameter_value), "%s",
             command.parameter_value);
    snprintf(result->reason, sizeof(result->reason), "%s",
             result->accepted ? "matched supported intent pattern" : command.reason);
    if (!routed && result->reason[0] == '\0')
        snprintf(result->reason, sizeof(result->reason), "HORUG rejected canonical pattern");
    Intent baseline = c_pattern_match(&command);
    result->c_agrees = baseline == result->intent;
    size_t used = 0;
    if (command.normalization_note[0]) {
        int n = snprintf(result->trace, sizeof(result->trace), "C normalization: %s\n",
                         command.normalization_note);
        if (n > 0) used = (size_t)n < sizeof(result->trace) ? (size_t)n : sizeof(result->trace) - 1;
    }
    if (result->reason[0] && !result->accepted && used < sizeof(result->trace)) {
        int n = snprintf(result->trace + used, sizeof(result->trace) - used,
                         "Policy: %s\n", result->reason);
        if (n > 0) used += (size_t)n < sizeof(result->trace) - used
            ? (size_t)n : sizeof(result->trace) - used - 1;
    }
    if (runtime_trace[0] && used < sizeof(result->trace))
        snprintf(result->trace + used, sizeof(result->trace) - used,
                 "HORUG transitions:\n%.1800s", runtime_trace);
    return true;
}

static void print_result(const char *input, const IntentResult *result,
                         const char *dataset_kind, Intent expected)
{
    printf("{\"input\":"); json_string(input);
    printf(",\"intent\":"); json_string(intent_name(result->intent));
    printf(",\"parameters\":{");
    if (result->parameter_name[0]) {
        json_string(result->parameter_name); putchar(':');
        json_string(result->parameter_value);
    }
    printf("},\"matched_rule\":"); json_string(result->matched_rule);
    printf(",\"accepted\":%s,\"reason\":", result->accepted ? "true" : "false");
    json_string(result->reason);
    printf(",\"explanation_trace\":"); json_string(result->trace);
    printf(",\"c_reference\":"); json_string(result->c_agrees ? "agrees" : "differs");
    if (dataset_kind) {
        printf(",\"dataset_kind\":"); json_string(dataset_kind);
        printf(",\"expected\":"); json_string(intent_name(expected));
    }
    puts("}");
}

static double elapsed_ns(struct timespec begin, struct timespec end)
{
    return ((double)(end.tv_sec - begin.tv_sec) * 1e9) +
           ((double)(end.tv_nsec - begin.tv_nsec));
}

static int evaluate_dataset(horug machine)
{
    enum { CLASSES = INTENT_COUNT };
    unsigned confusion[CLASSES][CLASSES] = {{0}};
    size_t correct = 0, unknown_total = 0, unknown_detected = 0;
    bool all_agree = true;
    for (size_t i = 0; i < sizeof(dataset) / sizeof(dataset[0]); ++i) {
        IntentResult result;
        recognize(machine, dataset[i].input, &result);
        print_result(dataset[i].input, &result, dataset[i].kind, dataset[i].expected);
        if (result.intent != dataset[i].expected)
            fprintf(stderr, "Dataset mismatch: '%s' predicted %s, expected %s.\n",
                    dataset[i].input, intent_name(result.intent),
                    intent_name(dataset[i].expected));
        ++confusion[dataset[i].expected][result.intent];
        correct += result.intent == dataset[i].expected;
        if (dataset[i].expected == UNKNOWN) {
            ++unknown_total;
            unknown_detected += result.intent == UNKNOWN;
        }
        all_agree &= result.c_agrees && result.intent == dataset[i].expected;
    }

    double macro_precision = 0.0, macro_recall = 0.0, macro_f1 = 0.0;
    for (int i = 0; i < CLASSES; ++i) {
        unsigned tp = confusion[i][i], fp = 0, fn = 0;
        for (int j = 0; j < CLASSES; ++j) {
            if (j != i) { fp += confusion[j][i]; fn += confusion[i][j]; }
        }
        double precision = tp + fp ? (double)tp / (double)(tp + fp) : 0.0;
        double recall = tp + fn ? (double)tp / (double)(tp + fn) : 0.0;
        double f1 = precision + recall ? 2.0 * precision * recall / (precision + recall) : 0.0;
        macro_precision += precision;
        macro_recall += recall;
        macro_f1 += f1;
    }
    macro_precision /= CLASSES;
    macro_recall /= CLASSES;
    macro_f1 /= CLASSES;

    struct timespec begin, end;
    const int repetitions = 100;
    volatile int timing_sink = 0;
    clock_gettime(CLOCK_MONOTONIC, &begin);
    for (int repeat = 0; repeat < repetitions; ++repeat) {
        for (size_t i = 0; i < sizeof(dataset) / sizeof(dataset[0]); ++i) {
            IntentResult result;
            recognize(machine, dataset[i].input, &result);
            timing_sink += result.intent;
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    double average_latency = elapsed_ns(begin, end) /
        ((double)repetitions * (double)(sizeof(dataset) / sizeof(dataset[0])));
    (void)timing_sink;

    printf("{\"metrics\":{\"examples\":%zu,\"accuracy\":%.4f,"
           "\"macro_precision\":%.4f,\"macro_recall\":%.4f,\"macro_f1\":%.4f,"
           "\"unknown_total\":%zu,\"unknown_detected\":%zu,"
           "\"unknown_recall\":%.4f,\"false_acceptance_rate\":%.4f,"
           "\"average_latency_ns\":%.0f,\"c_reference_agrees\":%s}}\n",
           sizeof(dataset) / sizeof(dataset[0]),
           (double)correct / (double)(sizeof(dataset) / sizeof(dataset[0])),
           macro_precision, macro_recall, macro_f1, unknown_total, unknown_detected,
           unknown_total ? (double)unknown_detected / unknown_total : 0.0,
           unknown_total ? (double)(unknown_total - unknown_detected) / unknown_total : 0.0,
           average_latency, all_agree ? "true" : "false");
    return all_agree && correct == sizeof(dataset) / sizeof(dataset[0]) ? 0 : 1;
}

int main(int argc, char **argv)
{
    bool evaluate = argc == 1 || (argc == 2 && strcmp(argv[1], "--evaluate") == 0);
    const char *input = NULL;
    if (argc == 3 && strcmp(argv[1], "--text") == 0) input = argv[2];
    else if (!evaluate) {
        fprintf(stderr, "Usage: %s [--evaluate | --text \"command\"]\n", argv[0]);
        return 2;
    }

    horug machine = {.start_state = -1, .total_states = 0, .states = NULL};
    if (!load_machine(&machine)) {
        fprintf(stderr, "Could not load intent definitions: %s\n", INTENT_HORG_PATH);
        horug_erase(&machine, false);
        return 2;
    }
    int result;
    if (input) {
        IntentResult recognized;
        recognize(machine, input, &recognized);
        print_result(input, &recognized, NULL, UNKNOWN);
        result = recognized.c_agrees ? 0 : 1;
    } else {
        result = evaluate_dataset(machine);
    }
    horug_erase(&machine, false);
    return result;
}
