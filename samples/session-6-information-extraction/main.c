#define _POSIX_C_SOURCE 200809L

#include "horug/horug_erase.h"
#include "horug/horug_engine/horug_byte_proc.h"
#include "horug_sequence.h"

#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

#define MAX_ENTITIES 128
#define ENTITY_TEXT 128
#define ENTITY_TRACE 256

typedef struct {
    char type[24];
    char value[ENTITY_TEXT];
    char normalized[ENTITY_TEXT];
    char field[32];
    char rule[64];
    char validation_error[64];
    size_t start;
    size_t end;
    bool valid;
    char trace[ENTITY_TRACE];
} Entity;

typedef struct {
    Entity entities[MAX_ENTITIES];
    size_t count;
    size_t horug_candidates;
    size_t c_disagreements;
} Extraction;

typedef struct {
    const char *type;
    const char *value;
    const char *normalized;
    size_t start;
    size_t end;
    bool valid;
} ExpectedEntity;

typedef struct {
    const char *input;
    const ExpectedEntity *expected;
    size_t expected_count;
    bool negative_document;
} CorpusDocument;

static const char *const sample_one =
    "2026-12-31 10:30:00 ERROR service=database code=503 host=192.168.1.10 user=ops@example.com retry=3.5 job_17";
static const char *const sample_two =
    "2026-02-30 WARN host=999.1.1.1 code=42 user=bad@host id=job_17";
static const char *const sample_three = "level=INFO level=ERROR";
static const char *const sample_four = "plain text without entities";
static const char *const sample_five = "é ERROR code=503";

#define EXPECT(type_, value_, norm_, start_, end_, valid_) \
    {type_, value_, norm_, start_, end_, valid_}

static const ExpectedEntity expected_one[] = {
    EXPECT("DATE", "2026-12-31", "2026-12-31", 0, 10, true),
    EXPECT("TIME", "10:30:00", "10:30:00", 11, 19, true),
    EXPECT("SEVERITY", "ERROR", "ERROR", 20, 25, true),
    EXPECT("KEY_VALUE", "service=database", "service=database", 26, 42, true),
    EXPECT("KEY_VALUE", "code=503", "code=503", 43, 51, true),
    EXPECT("ERROR_CODE", "503", "503", 48, 51, true),
    EXPECT("NUMERIC", "503", "503", 48, 51, true),
    EXPECT("KEY_VALUE", "host=192.168.1.10", "host=192.168.1.10", 52, 69, true),
    EXPECT("IPV4", "192.168.1.10", "192.168.1.10", 57, 69, true),
    EXPECT("KEY_VALUE", "user=ops@example.com", "user=ops@example.com", 70, 90, true),
    EXPECT("EMAIL", "ops@example.com", "ops@example.com", 75, 90, true),
    EXPECT("KEY_VALUE", "retry=3.5", "retry=3.5", 91, 100, true),
    EXPECT("NUMERIC", "3.5", "3.5", 97, 100, true),
    EXPECT("IDENTIFIER", "job_17", "job_17", 101, 107, true)
};
static const ExpectedEntity expected_two[] = {
    EXPECT("DATE", "2026-02-30", "2026-02-30", 0, 10, false),
    EXPECT("SEVERITY", "WARN", "WARN", 11, 15, true),
    EXPECT("KEY_VALUE", "host=999.1.1.1", "host=999.1.1.1", 16, 30, true),
    EXPECT("IPV4", "999.1.1.1", "999.1.1.1", 21, 30, false),
    EXPECT("KEY_VALUE", "code=42", "code=42", 31, 38, true),
    EXPECT("ERROR_CODE", "42", "42", 36, 38, false),
    EXPECT("NUMERIC", "42", "42", 36, 38, true),
    EXPECT("KEY_VALUE", "user=bad@host", "user=bad@host", 39, 52, true),
    EXPECT("KEY_VALUE", "id=job_17", "id=job_17", 53, 62, true),
    EXPECT("IDENTIFIER", "job_17", "job_17", 56, 62, true)
};
static const ExpectedEntity expected_three[] = {
    EXPECT("KEY_VALUE", "level=INFO", "level=info", 0, 10, true),
    EXPECT("SEVERITY", "INFO", "INFO", 6, 10, true),
    EXPECT("KEY_VALUE", "level=ERROR", "level=error", 11, 22, true),
    EXPECT("SEVERITY", "ERROR", "ERROR", 17, 22, true)
};
static const ExpectedEntity expected_five[] = {
    EXPECT("SEVERITY", "ERROR", "ERROR", 3, 8, true),
    EXPECT("KEY_VALUE", "code=503", "code=503", 9, 17, true),
    EXPECT("ERROR_CODE", "503", "503", 14, 17, true),
    EXPECT("NUMERIC", "503", "503", 14, 17, true)
};
static const CorpusDocument corpus[] = {
    {sample_one, expected_one, sizeof(expected_one) / sizeof(expected_one[0]), false},
    {sample_two, expected_two, sizeof(expected_two) / sizeof(expected_two[0]), false},
    {sample_three, expected_three, sizeof(expected_three) / sizeof(expected_three[0]), false},
    {sample_four, NULL, 0, true},
    {sample_five, expected_five, sizeof(expected_five) / sizeof(expected_five[0]), false}
};

typedef struct {
    const char *type;
    const char *const *symbols;
    size_t count;
} ReferencePattern;

static const char *const email_symbols[] = {"EMAIL_LOCAL", "AT", "EMAIL_DOMAIN", "DOT", "TLD"};
static const char *const date_symbols[] = {"DATE_YEAR4", "HYPHEN", "DATE_DIGIT2", "HYPHEN", "DATE_DIGIT2"};
static const char *const time_symbols[] = {"TIME_HOUR2", "COLON", "TIME_DIGIT2", "COLON", "TIME_DIGIT2"};
static const char *const ipv4_symbols[] = {"IP_PART", "DOT", "IP_PART", "DOT", "IP_PART", "DOT", "IP_PART"};
static const char *const id_symbols[] = {"IDENTIFIER_WORD"};
static const char *const error_bare_symbols[] = {"ERROR_PREFIX", "HYPHEN", "DIGIT_RUN"};
static const char *const error_field_symbols[] = {"CODE_KEY", "EQUALS", "DIGIT_RUN"};
static const char *const severity_symbols[] = {"SEVERITY_WORD"};
static const char *const kv_symbols[] = {"FIELD_KEY", "EQUALS", "FIELD_VALUE"};
static const char *const integer_symbols[] = {"DIGIT_RUN"};
static const char *const decimal_symbols[] = {"DIGIT_RUN", "DOT", "DIGIT_RUN"};
static const char *const signed_integer_symbols[] = {"SIGN", "DIGIT_RUN"};
static const char *const signed_decimal_symbols[] = {"SIGN", "DIGIT_RUN", "DOT", "DIGIT_RUN"};
static const ReferencePattern reference_patterns[] = {
    {"EMAIL", email_symbols, sizeof(email_symbols) / sizeof(email_symbols[0])},
    {"DATE", date_symbols, sizeof(date_symbols) / sizeof(date_symbols[0])},
    {"TIME", time_symbols, sizeof(time_symbols) / sizeof(time_symbols[0])},
    {"IPV4", ipv4_symbols, sizeof(ipv4_symbols) / sizeof(ipv4_symbols[0])},
    {"IDENTIFIER", id_symbols, sizeof(id_symbols) / sizeof(id_symbols[0])},
    {"ERROR_CODE", error_bare_symbols, sizeof(error_bare_symbols) / sizeof(error_bare_symbols[0])},
    {"ERROR_CODE", error_field_symbols, sizeof(error_field_symbols) / sizeof(error_field_symbols[0])},
    {"SEVERITY", severity_symbols, sizeof(severity_symbols) / sizeof(severity_symbols[0])},
    {"KEY_VALUE", kv_symbols, sizeof(kv_symbols) / sizeof(kv_symbols[0])},
    {"NUMERIC", integer_symbols, sizeof(integer_symbols) / sizeof(integer_symbols[0])},
    {"NUMERIC", decimal_symbols, sizeof(decimal_symbols) / sizeof(decimal_symbols[0])},
    {"NUMERIC", signed_integer_symbols, sizeof(signed_integer_symbols) / sizeof(signed_integer_symbols[0])},
    {"NUMERIC", signed_decimal_symbols, sizeof(signed_decimal_symbols) / sizeof(signed_decimal_symbols[0])}
};

static bool load_machine(horug *machine)
{
    FILE *file = fopen(EXTRACTION_HORG_PATH, "rb");
    if (!file) return false;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return false; }
    long size = ftell(file);
    if (size < 0 || fseek(file, 0, SEEK_SET) != 0) { fclose(file); return false; }
    char *text = malloc((size_t)size + 1);
    if (!text) { fclose(file); return false; }
    size_t got = fread(text, 1, (size_t)size, file);
    bool okay = got == (size_t)size && ferror(file) == 0;
    fclose(file);
    if (!okay) { free(text); return false; }
    text[size] = '\0';
    int status = horug_byte_proc(machine, (char *)EXTRACTION_HORG_PATH, text, false);
    free(text);
    return machine->states && machine->total_states > 0 &&
           machine->start_state >= 0 && (status == 0 || status == 1);
}

static const char *state_type(const char *state)
{
    if (strcmp(state, "EMAIL_DONE") == 0) return "EMAIL";
    if (strcmp(state, "DATE_DONE") == 0) return "DATE";
    if (strcmp(state, "TIME_DONE") == 0) return "TIME";
    if (strcmp(state, "IPV4_DONE") == 0) return "IPV4";
    if (strcmp(state, "IDENTIFIER_DONE") == 0) return "IDENTIFIER";
    if (strcmp(state, "ERROR_CODE_DONE") == 0) return "ERROR_CODE";
    if (strcmp(state, "SEVERITY_DONE") == 0) return "SEVERITY";
    if (strcmp(state, "KEY_VALUE_DONE") == 0) return "KEY_VALUE";
    if (strcmp(state, "NUMBER_INTEGER") == 0 || strcmp(state, "NUMBER_DECIMAL_DONE") == 0 ||
        strcmp(state, "NUMBER_SIGNED_INTEGER") == 0 || strcmp(state, "NUMBER_SIGNED_DECIMAL") == 0)
        return "NUMERIC";
    return NULL;
}

static const char *c_pattern_type(const char *const symbols[], size_t count)
{
    for (size_t p = 0; p < sizeof(reference_patterns) / sizeof(reference_patterns[0]); ++p) {
        if (reference_patterns[p].count != count) continue;
        bool same = true;
        for (size_t i = 0; i < count; ++i)
            if (strcmp(reference_patterns[p].symbols[i], symbols[i]) != 0) same = false;
        if (same) return reference_patterns[p].type;
    }
    return NULL;
}

static bool ascii_digit_string(const char *input, size_t start, size_t end)
{
    if (start >= end) return false;
    for (size_t i = start; i < end; ++i)
        if (!isdigit((unsigned char)input[i])) return false;
    return true;
}

static bool identifier_shape(const char *input, size_t start, size_t end)
{
    if (start >= end) return false;
    unsigned char first = (unsigned char)input[start];
    if (!(isalpha(first) || first == '_')) return false;
    bool marker = false;
    for (size_t i = start + 1; i < end; ++i) {
        unsigned char c = (unsigned char)input[i];
        if (!(isalnum(c) || c == '_' || c == '-')) return false;
        marker |= c == '_' || c == '-' || isdigit(c);
    }
    return marker;
}

static bool parse_date_shape(const char *input, size_t start, size_t end)
{
    return end - start == 10 && ascii_digit_string(input, start, start + 4) &&
        input[start + 4] == '-' && ascii_digit_string(input, start + 5, start + 7) &&
        input[start + 7] == '-' && ascii_digit_string(input, start + 8, end);
}

static bool parse_time_shape(const char *input, size_t start, size_t end)
{
    return end - start == 8 && ascii_digit_string(input, start, start + 2) &&
        input[start + 2] == ':' && ascii_digit_string(input, start + 3, start + 5) &&
        input[start + 5] == ':' && ascii_digit_string(input, start + 6, end);
}

static bool parse_ipv4_shape(const char *input, size_t start, size_t end,
                             size_t part_start[4], size_t part_end[4])
{
    size_t part = 0, begin = start;
    for (size_t i = start; i <= end; ++i) {
        if (i == end || input[i] == '.') {
            if (part >= 4 || !ascii_digit_string(input, begin, i) || i - begin > 3)
                return false;
            part_start[part] = begin;
            part_end[part++] = i;
            begin = i + 1;
        }
    }
    return part == 4;
}

static bool parse_email_shape(const char *input, size_t start, size_t end)
{
    size_t at = end, dot = end;
    for (size_t i = start; i < end; ++i) {
        if (input[i] == '@') {
            if (at != end) return false;
            at = i;
        }
    }
    if (at == start || at == end - 1 || at == end) return false;
    for (size_t i = at + 1; i < end; ++i) {
        if (input[i] == '.') {
            if (dot != end) return false;
            dot = i;
        }
    }
    if (dot == at + 1 || dot == end - 1 || dot == end || end - dot - 1 < 2)
        return false;
    for (size_t i = start; i < at; ++i) {
        unsigned char c = (unsigned char)input[i];
        if (!(isalnum(c) || c == '.' || c == '_' || c == '%' || c == '+' || c == '-')) return false;
    }
    for (size_t i = at + 1; i < dot; ++i) {
        unsigned char c = (unsigned char)input[i];
        if (!(isalnum(c) || c == '-')) return false;
    }
    for (size_t i = dot + 1; i < end; ++i)
        if (!isalpha((unsigned char)input[i])) return false;
    return true;
}

static bool parse_number_shape(const char *input, size_t start, size_t end,
                               const char *symbols[4], size_t *count)
{
    size_t at = start;
    bool sign = false;
    if (at < end && (input[at] == '-' || input[at] == '+')) {
        sign = true;
        ++at;
    }
    size_t dot = end;
    for (size_t i = at; i < end; ++i)
        if (input[i] == '.') { if (dot != end) return false; dot = i; }
    if (dot == end) {
        if (!ascii_digit_string(input, at, end)) return false;
        if (sign) { symbols[0] = "SIGN"; symbols[1] = "DIGIT_RUN"; *count = 2; }
        else { symbols[0] = "DIGIT_RUN"; *count = 1; }
        return true;
    }
    if (!ascii_digit_string(input, at, dot) || !ascii_digit_string(input, dot + 1, end)) return false;
    if (sign) {
        symbols[0] = "SIGN"; symbols[1] = "DIGIT_RUN";
        symbols[2] = "DOT"; symbols[3] = "DIGIT_RUN"; *count = 4;
    } else {
        symbols[0] = "DIGIT_RUN"; symbols[1] = "DOT";
        symbols[2] = "DIGIT_RUN"; *count = 3;
    }
    return true;
}

static bool is_severity(const char *input, size_t start, size_t end)
{
    static const char *const values[] = {"TRACE", "DEBUG", "INFO", "WARN", "WARNING", "ERROR", "FATAL"};
    char upper[24];
    if (end - start >= sizeof(upper)) return false;
    for (size_t i = start; i < end; ++i) upper[i - start] = (char)toupper((unsigned char)input[i]);
    upper[end - start] = '\0';
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
        if (strcmp(upper, values[i]) == 0) return true;
    return false;
}

static void copy_source(char *target, size_t capacity, const char *input,
                        size_t start, size_t end)
{
    size_t length = end - start;
    if (length >= capacity) length = capacity - 1;
    memcpy(target, input + start, length);
    target[length] = '\0';
}

static void validate_entity(Entity *entity)
{
    entity->valid = true;
    entity->validation_error[0] = '\0';
    snprintf(entity->normalized, sizeof(entity->normalized), "%s", entity->value);
    if (strcmp(entity->type, "DATE") == 0) {
        int year, month, day;
        if (sscanf(entity->value, "%4d-%2d-%2d", &year, &month, &day) != 3) {
            entity->valid = false;
            snprintf(entity->validation_error, sizeof(entity->validation_error), "invalid date syntax");
            return;
        }
        static const int month_days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
        bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
        int maximum = month >= 1 && month <= 12 ? month_days[month - 1] : 0;
        if (month == 2 && leap) ++maximum;
        if (year < 1 || month < 1 || month > 12 || day < 1 || day > maximum) {
            entity->valid = false;
            snprintf(entity->validation_error, sizeof(entity->validation_error), "calendar date out of range");
        }
    } else if (strcmp(entity->type, "TIME") == 0) {
        int hour, minute, second;
        if (sscanf(entity->value, "%2d:%2d:%2d", &hour, &minute, &second) != 3 ||
            hour > 23 || minute > 59 || second > 59) {
            entity->valid = false;
            snprintf(entity->validation_error, sizeof(entity->validation_error), "time component out of range");
        }
    } else if (strcmp(entity->type, "IPV4") == 0) {
        char copy[ENTITY_TEXT];
        snprintf(copy, sizeof(copy), "%s", entity->value);
        char *save = NULL, *part = strtok_r(copy, ".", &save);
        char normalized[ENTITY_TEXT] = {0};
        int octets = 0;
        bool okay = true;
        while (part) {
            char *endptr = NULL;
            long value = strtol(part, &endptr, 10);
            if (*endptr != '\0' || value < 0 || value > 255) okay = false;
            char piece[16];
            snprintf(piece, sizeof(piece), "%s%ld", octets ? "." : "", value);
            strncat(normalized, piece, sizeof(normalized) - strlen(normalized) - 1);
            ++octets;
            part = strtok_r(NULL, ".", &save);
        }
        if (octets != 4 || !okay) {
            entity->valid = false;
            snprintf(entity->validation_error, sizeof(entity->validation_error), "IPv4 octet must be 0 through 255");
        }
        if (octets == 4) snprintf(entity->normalized, sizeof(entity->normalized), "%s", normalized);
    } else if (strcmp(entity->type, "ERROR_CODE") == 0) {
        const char *digits = entity->value;
        const char *hyphen = strrchr(entity->value, '-');
        if (hyphen) digits = hyphen + 1;
        char *endptr = NULL;
        long code = strtol(digits, &endptr, 10);
        if (*digits == '\0' || *endptr != '\0' || code < 100 || code > 599) {
            entity->valid = false;
            snprintf(entity->validation_error, sizeof(entity->validation_error), "supported error codes are 100 through 599");
        }
        if (*digits) snprintf(entity->normalized, sizeof(entity->normalized), "%ld", code);
    } else if (strcmp(entity->type, "NUMERIC") == 0) {
        char *endptr = NULL;
        double value = strtod(entity->value, &endptr);
        if (*entity->value == '\0' || *endptr != '\0' || !isfinite(value)) {
            entity->valid = false;
            snprintf(entity->validation_error, sizeof(entity->validation_error), "numeric value is not finite");
        } else {
            snprintf(entity->normalized, sizeof(entity->normalized), "%.15g", value);
        }
    } else if (strcmp(entity->type, "SEVERITY") == 0 ||
               strcmp(entity->type, "IDENTIFIER") == 0 ||
               strcmp(entity->type, "EMAIL") == 0) {
        for (size_t i = 0; entity->value[i]; ++i)
            entity->normalized[i] = (char)tolower((unsigned char)entity->value[i]);
        entity->normalized[strlen(entity->value)] = '\0';
        if (strcmp(entity->type, "SEVERITY") == 0)
            for (size_t i = 0; entity->value[i]; ++i)
                entity->normalized[i] = (char)toupper((unsigned char)entity->value[i]);
    } else if (strcmp(entity->type, "KEY_VALUE") == 0) {
        const char *equals = strchr(entity->value, '=');
        if (!equals || equals == entity->value || equals[1] == '\0') {
            entity->valid = false;
            snprintf(entity->validation_error, sizeof(entity->validation_error), "field needs a nonempty key and value");
        } else {
            size_t key_length = (size_t)(equals - entity->value);
            for (size_t i = 0; i < key_length && i + 1 < sizeof(entity->normalized); ++i)
                entity->normalized[i] = (char)tolower((unsigned char)entity->value[i]);
            entity->normalized[key_length] = '=';
            size_t j = key_length + 1;
            for (size_t i = 0; equals[1 + i] && j + 1 < sizeof(entity->normalized); ++i, ++j)
                entity->normalized[j] = (char)tolower((unsigned char)equals[1 + i]);
            entity->normalized[j] = '\0';
        }
    }
}

static bool emit_candidate(Extraction *out, horug machine, const char *input,
                           size_t start, size_t end, const char *field,
                           const char *const symbols[], size_t symbol_count)
{
    if (out->count >= MAX_ENTITIES || start >= end) return false;
    char final_state[HORUG_SEQUENCE_STATE_CAPACITY];
    char trace[HORUG_SEQUENCE_TRACE_CAPACITY];
    ++out->horug_candidates;
    bool routed = horug_sequence_replay(machine, symbols, symbol_count,
        final_state, sizeof(final_state), trace, sizeof(trace));
    if (!routed) return false;
    const char *type = state_type(final_state);
    if (!type) return false;
    const char *reference = c_pattern_type(symbols, symbol_count);
    if (!reference || strcmp(reference, type) != 0) ++out->c_disagreements;

    Entity *entity = &out->entities[out->count++];
    memset(entity, 0, sizeof(*entity));
    snprintf(entity->type, sizeof(entity->type), "%s", type);
    entity->start = start;
    entity->end = end;
    copy_source(entity->value, sizeof(entity->value), input, start, end);
    if (field) snprintf(entity->field, sizeof(entity->field), "%s", field);
    snprintf(entity->rule, sizeof(entity->rule), "%s", final_state);
    snprintf(entity->trace, sizeof(entity->trace), "%.255s", trace);
    validate_entity(entity);
    return true;
}

static bool emit_date(Extraction *out, horug machine, const char *input,
                      size_t start, size_t end, const char *field)
{
    if (!parse_date_shape(input, start, end)) return false;
    const char *symbols[] = {"DATE_YEAR4", "HYPHEN", "DATE_DIGIT2", "HYPHEN", "DATE_DIGIT2"};
    return emit_candidate(out, machine, input, start, end, field,
                          symbols, sizeof(symbols) / sizeof(symbols[0]));
}

static bool emit_time(Extraction *out, horug machine, const char *input,
                      size_t start, size_t end, const char *field)
{
    if (!parse_time_shape(input, start, end)) return false;
    const char *symbols[] = {"TIME_HOUR2", "COLON", "TIME_DIGIT2", "COLON", "TIME_DIGIT2"};
    return emit_candidate(out, machine, input, start, end, field,
                          symbols, sizeof(symbols) / sizeof(symbols[0]));
}

static bool emit_ipv4(Extraction *out, horug machine, const char *input,
                      size_t start, size_t end, const char *field)
{
    size_t part_start[4], part_end[4];
    if (!parse_ipv4_shape(input, start, end, part_start, part_end)) return false;
    const char *symbols[] = {"IP_PART", "DOT", "IP_PART", "DOT", "IP_PART", "DOT", "IP_PART"};
    return emit_candidate(out, machine, input, start, end, field,
                          symbols, sizeof(symbols) / sizeof(symbols[0]));
}

static bool emit_email(Extraction *out, horug machine, const char *input,
                       size_t start, size_t end, const char *field)
{
    if (!parse_email_shape(input, start, end)) return false;
    const char *symbols[] = {"EMAIL_LOCAL", "AT", "EMAIL_DOMAIN", "DOT", "TLD"};
    return emit_candidate(out, machine, input, start, end, field,
                          symbols, sizeof(symbols) / sizeof(symbols[0]));
}

static bool emit_severity(Extraction *out, horug machine, const char *input,
                          size_t start, size_t end, const char *field)
{
    if (!is_severity(input, start, end)) return false;
    const char *symbols[] = {"SEVERITY_WORD"};
    return emit_candidate(out, machine, input, start, end, field, symbols, 1);
}

static bool emit_identifier(Extraction *out, horug machine, const char *input,
                            size_t start, size_t end, const char *field)
{
    if (!identifier_shape(input, start, end)) return false;
    const char *symbols[] = {"IDENTIFIER_WORD"};
    return emit_candidate(out, machine, input, start, end, field, symbols, 1);
}

static bool emit_number(Extraction *out, horug machine, const char *input,
                        size_t start, size_t end, const char *field)
{
    const char *symbols[4];
    size_t count = 0;
    if (!parse_number_shape(input, start, end, symbols, &count)) return false;
    return emit_candidate(out, machine, input, start, end, field, symbols, count);
}

static bool emit_error_bare(Extraction *out, horug machine, const char *input,
                            size_t start, size_t end, const char *field)
{
    if (end - start < 5 || toupper((unsigned char)input[start]) != 'E' ||
        toupper((unsigned char)input[start + 1]) != 'R' ||
        toupper((unsigned char)input[start + 2]) != 'R' || input[start + 3] != '-' ||
        !ascii_digit_string(input, start + 4, end)) return false;
    const char *symbols[] = {"ERROR_PREFIX", "HYPHEN", "DIGIT_RUN"};
    return emit_candidate(out, machine, input, start, end, field, symbols, 3);
}

static bool emit_error_field(Extraction *out, horug machine, const char *input,
                             size_t start, size_t end, const char *field)
{
    if (!ascii_digit_string(input, start, end)) return false;
    const char *symbols[] = {"CODE_KEY", "EQUALS", "DIGIT_RUN"};
    return emit_candidate(out, machine, input, start, end, field, symbols, 3);
}

static void process_value(Extraction *out, horug machine, const char *input,
                          size_t start, size_t end, const char *field)
{
    if (emit_date(out, machine, input, start, end, field)) return;
    if (emit_time(out, machine, input, start, end, field)) return;
    if (emit_severity(out, machine, input, start, end, field)) return;
    if (emit_ipv4(out, machine, input, start, end, field)) return;
    if (emit_email(out, machine, input, start, end, field)) return;
    if (strcmp(field, "code") == 0) {
        bool error = emit_error_field(out, machine, input, start, end, field);
        bool number = emit_number(out, machine, input, start, end, field);
        (void)error; (void)number;
        return;
    }
    if (emit_error_bare(out, machine, input, start, end, field)) return;
    if (emit_number(out, machine, input, start, end, field)) return;
    (void)emit_identifier(out, machine, input, start, end, field);
}

static bool field_key_shape(const char *input, size_t start, size_t end)
{
    if (start >= end || !(isalpha((unsigned char)input[start]) || input[start] == '_')) return false;
    for (size_t i = start + 1; i < end; ++i)
        if (!(isalnum((unsigned char)input[i]) || input[i] == '_')) return false;
    return true;
}

static void process_token(Extraction *out, horug machine, const char *input,
                          size_t start, size_t end)
{
    while (start < end && strchr("([{\"'", input[start])) ++start;
    while (end > start && strchr(",;!?)]}\"'", input[end - 1])) --end;
    if (start >= end) return;

    size_t equals = end;
    for (size_t i = start; i < end; ++i) {
        if (input[i] == '=') {
            if (equals != end) return;
            equals = i;
        }
    }
    if (equals != end) {
        if (!field_key_shape(input, start, equals) || equals + 1 >= end) return;
        char key[32];
        copy_source(key, sizeof(key), input, start, equals);
        for (size_t i = 0; key[i]; ++i) key[i] = (char)tolower((unsigned char)key[i]);
        const char *symbols[] = {"FIELD_KEY", "EQUALS", "FIELD_VALUE"};
        (void)emit_candidate(out, machine, input, start, end, NULL, symbols, 3);
        process_value(out, machine, input, equals + 1, end, key);
        return;
    }

    if (emit_date(out, machine, input, start, end, NULL)) return;
    if (emit_time(out, machine, input, start, end, NULL)) return;
    if (emit_severity(out, machine, input, start, end, NULL)) return;
    if (emit_ipv4(out, machine, input, start, end, NULL)) return;
    if (emit_email(out, machine, input, start, end, NULL)) return;
    if (emit_error_bare(out, machine, input, start, end, NULL)) return;
    if (emit_number(out, machine, input, start, end, NULL)) return;
    (void)emit_identifier(out, machine, input, start, end, NULL);
}

static void extract_document(Extraction *out, horug machine, const char *input)
{
    memset(out, 0, sizeof(*out));
    size_t length = strlen(input), at = 0;
    while (at < length) {
        while (at < length && isspace((unsigned char)input[at])) ++at;
        size_t start = at;
        while (at < length && !isspace((unsigned char)input[at])) ++at;
        if (start < at) process_token(out, machine, input, start, at);
    }
}

static bool entity_matches_expected(const Entity *entity, const ExpectedEntity *expected)
{
    return strcmp(entity->type, expected->type) == 0 &&
        strcmp(entity->value, expected->value) == 0 &&
        entity->start == expected->start && entity->end == expected->end &&
        entity->valid == expected->valid;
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

static void print_extraction(const char *input, const Extraction *out)
{
    printf("{\"input\":"); json_string(input);
    printf(",\"entities\":[");
    for (size_t i = 0; i < out->count; ++i) {
        const Entity *entity = &out->entities[i];
        if (i) putchar(',');
        printf("{\"type\":"); json_string(entity->type);
        printf(",\"value\":"); json_string(entity->value);
        printf(",\"normalized\":"); json_string(entity->normalized);
        printf(",\"start_byte\":%zu,\"end_byte\":%zu,\"valid\":%s",
               entity->start, entity->end, entity->valid ? "true" : "false");
        if (entity->field[0]) { printf(",\"parent_field\":"); json_string(entity->field); }
        if (entity->validation_error[0]) {
            printf(",\"validation_error\":"); json_string(entity->validation_error);
        }
        printf(",\"matched_rule\":"); json_string(entity->rule);
        printf(",\"horug_trace\":"); json_string(entity->trace);
        putchar('}');
    }
    printf("],\"accepted_entity_count\":%zu,\"c_reference_disagreements\":%zu}\n",
           out->count, out->c_disagreements);
}

static void evaluate_annotations(horug machine, size_t *tp, size_t *fp,
                                 size_t *fn, size_t *normalization_correct,
                                 size_t *normalization_total, size_t *false_positive_docs,
                                 size_t *negative_docs, size_t *c_disagreements)
{
    *tp = *fp = *fn = *normalization_correct = *normalization_total = 0;
    *false_positive_docs = *negative_docs = *c_disagreements = 0;
    for (size_t d = 0; d < sizeof(corpus) / sizeof(corpus[0]); ++d) {
        Extraction result;
        extract_document(&result, machine, corpus[d].input);
        print_extraction(corpus[d].input, &result);
        *c_disagreements += result.c_disagreements;
        if (corpus[d].negative_document) {
            ++*negative_docs;
            *false_positive_docs += result.count > 0;
        }
        bool *matched = calloc(corpus[d].expected_count ? corpus[d].expected_count : 1, sizeof(bool));
        if (!matched) continue;
        for (size_t i = 0; i < result.count; ++i) {
            bool found = false;
            for (size_t j = 0; j < corpus[d].expected_count; ++j) {
                if (!matched[j] && entity_matches_expected(&result.entities[i], &corpus[d].expected[j])) {
                    matched[j] = true;
                    found = true;
                    ++*tp;
                    ++*normalization_total;
                    *normalization_correct += strcmp(result.entities[i].normalized,
                                                     corpus[d].expected[j].normalized) == 0;
                    break;
                }
            }
            if (!found) ++*fp;
        }
        for (size_t j = 0; j < corpus[d].expected_count; ++j) *fn += !matched[j];
        free(matched);
    }
}

static int evaluate(horug machine)
{
    size_t tp, fp, fn, norm_correct, norm_total, fp_docs, negative_docs, disagreements;
    evaluate_annotations(machine, &tp, &fp, &fn, &norm_correct, &norm_total,
                         &fp_docs, &negative_docs, &disagreements);
    double precision = tp + fp ? (double)tp / (double)(tp + fp) : 0.0;
    double recall = tp + fn ? (double)tp / (double)(tp + fn) : 0.0;
    double f1 = precision + recall ? 2.0 * precision * recall / (precision + recall) : 0.0;

    const int repetitions = 500;
    struct timespec begin, end;
    volatile size_t sink = 0;
    clock_gettime(CLOCK_MONOTONIC, &begin);
    for (int repeat = 0; repeat < repetitions; ++repeat) {
        for (size_t d = 0; d < sizeof(corpus) / sizeof(corpus[0]); ++d) {
            Extraction result;
            extract_document(&result, machine, corpus[d].input);
            sink += result.count;
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    double seconds = (double)(end.tv_sec - begin.tv_sec) +
        (double)(end.tv_nsec - begin.tv_nsec) / 1e9;
    size_t bytes_per_pass = 0;
    for (size_t d = 0; d < sizeof(corpus) / sizeof(corpus[0]); ++d)
        bytes_per_pass += strlen(corpus[d].input);
    double throughput = seconds > 0 ? (double)(bytes_per_pass * repetitions) / seconds : 0.0;
    struct rusage usage;
    getrusage(RUSAGE_SELF, &usage);
    size_t transitions = 0;
    for (int i = 0; i < machine.total_states; ++i) transitions += (size_t)machine.states[i].total_trans;
    FILE *rule_file = fopen(EXTRACTION_HORG_PATH, "rb");
    long rule_bytes = -1;
    if (rule_file && fseek(rule_file, 0, SEEK_END) == 0) rule_bytes = ftell(rule_file);
    if (rule_file) fclose(rule_file);
    (void)sink;

    printf("{\"metrics\":{\"exact_span_precision\":%.4f,\"exact_span_recall\":%.4f,"
           "\"exact_span_f1\":%.4f,\"normalization_correct\":%zu,"
           "\"normalization_total\":%zu,\"normalization_accuracy\":%.4f,"
           "\"false_positive_rate_document\":%.4f,\"negative_documents\":%zu,"
           "\"false_positive_documents\":%zu,\"throughput_bytes_per_second\":%.0f,"
           "\"peak_rss_kb\":%ld,\"horg_rule_bytes\":%ld,\"horg_states\":%d,"
           "\"horg_transitions\":%zu,\"c_reference_disagreements\":%zu}}\n",
           precision, recall, f1, norm_correct, norm_total,
           norm_total ? (double)norm_correct / (double)norm_total : 0.0,
           negative_docs ? (double)fp_docs / (double)negative_docs : 0.0,
           negative_docs, fp_docs, throughput, usage.ru_maxrss, rule_bytes,
           machine.total_states, transitions, disagreements);
    return fp == 0 && fn == 0 && disagreements == 0 && fp_docs == 0 ? 0 : 1;
}

int main(int argc, char **argv)
{
    bool do_evaluate = argc == 1 || (argc == 2 && strcmp(argv[1], "--evaluate") == 0);
    const char *input = NULL;
    if (argc == 3 && strcmp(argv[1], "--text") == 0) input = argv[2];
    else if (!do_evaluate) {
        fprintf(stderr, "Usage: %s [--evaluate | --text \"log text\"]\n", argv[0]);
        return 2;
    }
    horug machine = {.start_state = -1, .total_states = 0, .states = NULL};
    if (!load_machine(&machine)) {
        fprintf(stderr, "Could not load entity definitions: %s\n", EXTRACTION_HORG_PATH);
        horug_erase(&machine, false);
        return 2;
    }
    int result;
    if (input) {
        Extraction extraction;
        extract_document(&extraction, machine, input);
        print_extraction(input, &extraction);
        result = extraction.c_disagreements ? 1 : 0;
    } else {
        result = evaluate(machine);
    }
    horug_erase(&machine, false);
    return result;
}
