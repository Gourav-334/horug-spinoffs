#include "nlp.h"

#include "horug/horug_erase.h"
#include "horug/horug_engine/horug_byte_proc.h"
#include "horug/horug_log/horug_log_clean.h"
#include "horug/horug_str_test.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_GRAMMAR_SYMBOLS 32
#define MAX_TRACE_ROWS 32

typedef struct {
    const char *name;
    const char *const *symbols;
    size_t count;
} Pattern;

static const char *const decl_singular[] = {
    "DET", "NOUN_SG", "VERB_3SG", "DET", "NOUN_SG", "PERIOD"
};
static const char *const decl_progressive[] = {
    "NOUN_PL", "AUX_PL", "VERB_ING", "PERIOD"
};
static const char *const imperative[] = {
    "VERB_BASE", "DET", "NOUN_SG", "PERIOD"
};
static const char *const question[] = {
    "AUX_SG", "DET", "NOUN_SG", "ADJ", "QUESTION_MARK"
};
static const Pattern patterns[] = {
    {"declarative", decl_singular, sizeof(decl_singular) / sizeof(decl_singular[0])},
    {"declarative", decl_progressive, sizeof(decl_progressive) / sizeof(decl_progressive[0])},
    {"imperative", imperative, sizeof(imperative) / sizeof(imperative[0])},
    {"yes_no_question", question, sizeof(question) / sizeof(question[0])}
};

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

static size_t get_symbols(const NlpDocument *document, char **symbols)
{
    size_t count = 0;
    for (size_t i = 0; i < document->count; ++i) {
        const NlpToken *token = &document->tokens[i];
        if (token->whitespace) continue;
        if (count >= MAX_GRAMMAR_SYMBOLS) return 0;
        symbols[count++] = (char *)token->grammar_symbol;
    }
    return count;
}

static const char *c_pattern_recognizer(char **symbols, size_t count)
{
    for (size_t p = 0; p < sizeof(patterns) / sizeof(patterns[0]); ++p) {
        if (patterns[p].count != count) continue;
        bool match = true;
        for (size_t i = 0; i < count; ++i)
            if (strcmp(patterns[p].symbols[i], symbols[i]) != 0) match = false;
        if (match) return patterns[p].name;
    }
    return "rejected";
}

static void json_string(const char *text)
{
    putchar('"');
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        if (*p == '"' || *p == '\\') { putchar('\\'); putchar(*p); }
        else if (*p == '\n') fputs("\\n", stdout);
        else if (*p == '\r') fputs("\\r", stdout);
        else if (*p == '\t') fputs("\\t", stdout);
        else if (*p < 0x20) printf("\\u%04x", *p);
        else putchar(*p);
    }
    putchar('"');
}

static const char *horug_recognize(horug machine, char **symbols, size_t count,
                                   char trace[][256], size_t *trace_count)
{
    horug_log_ll log = {.head = NULL, .tail = NULL, .total_nodes = 0};
    horug_state *state = horug_str_test(machine, symbols, (int)count, &log, false);
    *trace_count = 0;
    for (horug_log_node *node = log.head; node && *trace_count < MAX_TRACE_ROWS;
         node = node->next) {
        if (node->sym && node->trans_state) {
            snprintf(trace[*trace_count], 256, "%s --[%s]--> %s",
                     node->cur_state, node->sym, node->trans_state);
            ++*trace_count;
        }
    }
    const char *result = "rejected";
    if (state && state->type[ACCEPT_STATE]) result = state->name;
    static char saved[64];
    snprintf(saved, sizeof(saved), "%s", result);
    horug_log_clean(&log, false);
    if (strcmp(saved, "DECLARATIVE") == 0) return "declarative";
    if (strcmp(saved, "IMPERATIVE") == 0) return "imperative";
    if (strcmp(saved, "QUESTION") == 0) return "yes_no_question";
    return "rejected";
}

static bool analyze_one(horug machine, const char *input, const char *expected,
                        bool print_result)
{
    NlpDocument document;
    if (!nlp_analyze(input, &document)) return false;
    char *symbols[MAX_GRAMMAR_SYMBOLS];
    size_t symbol_count = get_symbols(&document, symbols);
    char trace[MAX_TRACE_ROWS][256] = {{0}};
    size_t trace_count = 0;
    const char *horug_pattern = symbol_count
        ? horug_recognize(machine, symbols, symbol_count, trace, &trace_count)
        : "rejected";
    const char *c_pattern_name = symbol_count
        ? c_pattern_recognizer(symbols, symbol_count) : "rejected";
    bool accepted = strcmp(horug_pattern, "rejected") != 0;
    bool consistent = strcmp(horug_pattern, c_pattern_name) == 0;
    if (!consistent || (expected && (accepted != (strcmp(expected, "rejected") != 0) ||
                                     strcmp(horug_pattern, expected) != 0)))
        return false;

    if (print_result) {
        printf("{\"input\":"); json_string(input);
        printf(",\"tokens\":[");
        for (size_t i = 0; i < document.count; ++i) {
            const NlpToken *token = &document.tokens[i];
            if (i) putchar(',');
            printf("{\"original\":"); json_string(token->original);
            printf(",\"normalized\":"); json_string(token->normalized);
            printf(",\"category\":"); json_string(token->category);
            printf(",\"lemma\":"); json_string(token->lemma);
            printf(",\"morphology\":"); json_string(token->morphology);
            printf(",\"grammar_symbol\":"); json_string(token->grammar_symbol);
            putchar('}');
        }
        printf("],\"pattern\":"); json_string(horug_pattern);
        printf(",\"accepted\":%s,\"c_reference\":", accepted ? "true" : "false");
        json_string(c_pattern_name);
        printf(",\"execution_trace\":[");
        for (size_t i = 0; i < trace_count; ++i) {
            if (i) putchar(',');
            json_string(trace[i]);
        }
        puts("]}");
    }
    return true;
}

typedef struct {
    const char *text;
    const char *pattern;
} CorpusCase;

static const CorpusCase corpus[] = {
    {"The player kicks the ball.", "declarative"},
    {"Open the door.", "imperative"},
    {"Is the device connected?", "yes_no_question"},
    {"Players are running.", "declarative"},
    {"The player kick the ball.", "rejected"},
    {"The player quickly kicks the ball.", "rejected"},
    {"The player kicks 2 balls.", "rejected"},
    {"The player kicks the ball?", "rejected"},
    {"The ball.", "rejected"}
};

int main(int argc, char **argv)
{
    bool run_corpus = argc == 1 || (argc == 2 && strcmp(argv[1], "--corpus") == 0);
    const char *single_text = NULL;
    if (argc == 3 && strcmp(argv[1], "--text") == 0) single_text = argv[2];
    else if (!run_corpus) {
        fprintf(stderr, "Usage: %s [--corpus | --text \"sentence\"]\n", argv[0]);
        return 2;
    }

    horug machine = {.start_state = -1, .total_states = 0, .states = NULL};
    if (!load_machine(HORUG_DEFINITION_PATH, &machine)) {
        fprintf(stderr, "Could not load HORUG grammar: %s\n", HORUG_DEFINITION_PATH);
        horug_erase(&machine, false);
        return 2;
    }

    bool ok = true;
    if (single_text) {
        ok = analyze_one(machine, single_text, NULL, true);
    } else {
        for (size_t i = 0; i < sizeof(corpus) / sizeof(corpus[0]); ++i)
            ok &= analyze_one(machine, corpus[i].text, corpus[i].pattern, true);
    }
    horug_erase(&machine, false);
    return ok ? 0 : 1;
}
