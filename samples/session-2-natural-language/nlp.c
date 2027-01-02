#include "nlp.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *word;
    const char *category;
    const char *lemma;
    const char *morphology;
    const char *symbol;
} Lexeme;

static const Lexeme exact_words[] = {
    {"the", "DETERMINER", "the", "base", "DET"},
    {"a", "DETERMINER", "a", "base", "DET"},
    {"an", "DETERMINER", "an", "base", "DET"},
    {"player", "NOUN", "player", "singular", "NOUN_SG"},
    {"ball", "NOUN", "ball", "singular", "NOUN_SG"},
    {"door", "NOUN", "door", "singular", "NOUN_SG"},
    {"device", "NOUN", "device", "singular", "NOUN_SG"},
    {"kick", "VERB", "kick", "base", "VERB_BASE"},
    {"open", "VERB", "open", "base", "VERB_BASE"},
    {"run", "VERB", "run", "base", "VERB_BASE"},
    {"kicks", "VERB", "kick", "third-person singular", "VERB_3SG"},
    {"opens", "VERB", "open", "third-person singular", "VERB_3SG"},
    {"is", "AUXILIARY", "be", "present singular", "AUX_SG"},
    {"are", "AUXILIARY", "be", "present plural", "AUX_PL"},
    {"connected", "ADJECTIVE", "connect", "-ed participle", "ADJ"},
    {"running", "VERB", "run", "-ing gerund", "VERB_ING"}
};

static bool known_noun(const char *word)
{
    static const char *nouns[] = {"player", "ball", "door", "device"};
    for (size_t i = 0; i < sizeof(nouns) / sizeof(nouns[0]); ++i)
        if (strcmp(word, nouns[i]) == 0) return true;
    return false;
}

static bool known_verb(const char *word)
{
    static const char *verbs[] = {"kick", "open", "run", "connect"};
    for (size_t i = 0; i < sizeof(verbs) / sizeof(verbs[0]); ++i)
        if (strcmp(word, verbs[i]) == 0) return true;
    return false;
}

static void set_lexical(NlpToken *token, const Lexeme *entry)
{
    snprintf(token->category, sizeof(token->category), "%s", entry->category);
    snprintf(token->lemma, sizeof(token->lemma), "%s", entry->lemma);
    snprintf(token->morphology, sizeof(token->morphology), "%s", entry->morphology);
    snprintf(token->grammar_symbol, sizeof(token->grammar_symbol), "%s", entry->symbol);
}

static void classify(NlpToken *token)
{
    const char *word = token->normalized;
    for (size_t i = 0; i < sizeof(exact_words) / sizeof(exact_words[0]); ++i) {
        if (strcmp(word, exact_words[i].word) == 0) {
            set_lexical(token, &exact_words[i]);
            return;
        }
    }

    size_t length = strlen(word);
    if (length > 1 && word[length - 1] == 's') {
        char root[NLP_TOKEN_TEXT];
        snprintf(root, sizeof(root), "%s", word);
        root[length - 1] = '\0';
        if (known_noun(root)) {
            snprintf(token->category, sizeof(token->category), "NOUN");
            snprintf(token->lemma, sizeof(token->lemma), "%s", root);
            snprintf(token->morphology, sizeof(token->morphology), "regular -s plural");
            snprintf(token->grammar_symbol, sizeof(token->grammar_symbol), "NOUN_PL");
            return;
        }
        if (known_verb(root)) {
            snprintf(token->category, sizeof(token->category), "VERB");
            snprintf(token->lemma, sizeof(token->lemma), "%s", root);
            snprintf(token->morphology, sizeof(token->morphology), "regular third-person -s");
            snprintf(token->grammar_symbol, sizeof(token->grammar_symbol), "VERB_3SG");
            return;
        }
    }

    if (length > 4 && strcmp(word + length - 3, "ing") == 0) {
        char root[NLP_TOKEN_TEXT];
        snprintf(root, sizeof(root), "%s", word);
        root[length - 3] = '\0';
        size_t root_length = strlen(root);
        if (root_length > 2 && root[root_length - 1] == root[root_length - 2])
            root[root_length - 1] = '\0';
        if (known_verb(root)) {
            snprintf(token->category, sizeof(token->category), "VERB");
            snprintf(token->lemma, sizeof(token->lemma), "%s", root);
            snprintf(token->morphology, sizeof(token->morphology), "regular -ing gerund");
            snprintf(token->grammar_symbol, sizeof(token->grammar_symbol), "VERB_ING");
            return;
        }
    }

    if (length > 2 && strcmp(word + length - 2, "ed") == 0) {
        char root[NLP_TOKEN_TEXT];
        snprintf(root, sizeof(root), "%s", word);
        root[length - 2] = '\0';
        if (known_verb(root)) {
            snprintf(token->category, sizeof(token->category), "ADJECTIVE");
            snprintf(token->lemma, sizeof(token->lemma), "%s", root);
            snprintf(token->morphology, sizeof(token->morphology), "regular -ed participle");
            snprintf(token->grammar_symbol, sizeof(token->grammar_symbol), "ADJ");
            return;
        }
    }

    snprintf(token->category, sizeof(token->category), "OTHER");
    snprintf(token->lemma, sizeof(token->lemma), "%s", word);
    snprintf(token->morphology, sizeof(token->morphology), "unsupported word");
    snprintf(token->grammar_symbol, sizeof(token->grammar_symbol), "OTHER");
}

static bool add_token(NlpDocument *document, const char *start, size_t length,
                      bool whitespace, bool word, bool number)
{
    if (document->count >= NLP_MAX_TOKENS || length >= NLP_TOKEN_TEXT) {
        snprintf(document->error, sizeof(document->error), "input exceeds the sample token limits");
        return false;
    }
    NlpToken *token = &document->tokens[document->count++];
    memset(token, 0, sizeof(*token));
    memcpy(token->original, start, length);
    token->original[length] = '\0';
    token->whitespace = whitespace;
    if (whitespace) {
        snprintf(token->normalized, sizeof(token->normalized), "<whitespace>");
        snprintf(token->category, sizeof(token->category), "WHITESPACE");
        snprintf(token->lemma, sizeof(token->lemma), "<whitespace>");
        snprintf(token->morphology, sizeof(token->morphology), "preserved separator");
        token->grammar_symbol[0] = '\0';
        return true;
    }

    for (size_t i = 0; i < length; ++i)
        token->normalized[i] = (char)tolower((unsigned char)start[i]);
    token->normalized[length] = '\0';
    if (word) {
        classify(token);
    } else if (number) {
        snprintf(token->category, sizeof(token->category), "NUMBER");
        snprintf(token->lemma, sizeof(token->lemma), "%s", token->normalized);
        snprintf(token->morphology, sizeof(token->morphology), "integer");
        snprintf(token->grammar_symbol, sizeof(token->grammar_symbol), "NUMBER");
    } else {
        const char *category = "PUNCTUATION";
        const char *symbol = "PUNCT_OTHER";
        if (strcmp(token->normalized, ".") == 0) symbol = "PERIOD";
        else if (strcmp(token->normalized, "?") == 0) symbol = "QUESTION_MARK";
        else if (strcmp(token->normalized, ",") == 0) symbol = "COMMA";
        else if (strcmp(token->normalized, "!") == 0) symbol = "EXCLAMATION";
        else category = "OTHER";
        snprintf(token->category, sizeof(token->category), "%s", category);
        snprintf(token->lemma, sizeof(token->lemma), "%s", token->normalized);
        snprintf(token->morphology, sizeof(token->morphology), "not applicable");
        snprintf(token->grammar_symbol, sizeof(token->grammar_symbol), "%s", symbol);
    }
    return true;
}

bool nlp_analyze(const char *input, NlpDocument *document)
{
    if (!input || !document) return false;
    memset(document, 0, sizeof(*document));
    size_t i = 0;
    while (input[i] != '\0') {
        size_t start = i;
        bool whitespace = isspace((unsigned char)input[i]) != 0;
        bool word = isalpha((unsigned char)input[i]) != 0;
        bool number = isdigit((unsigned char)input[i]) != 0;
        if (whitespace) {
            while (isspace((unsigned char)input[i])) ++i;
        } else if (word) {
            while (isalpha((unsigned char)input[i])) ++i;
        } else if (number) {
            while (isdigit((unsigned char)input[i])) ++i;
        } else {
            ++i;
        }
        if (!add_token(document, input + start, i - start, whitespace, word, number))
            return false;
    }
    return document->count > 0;
}
