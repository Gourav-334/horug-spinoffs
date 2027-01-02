#ifndef SESSION2_NLP_H
#define SESSION2_NLP_H

#include <stdbool.h>
#include <stddef.h>

#define NLP_MAX_TOKENS 64
#define NLP_TOKEN_TEXT 64
#define NLP_CATEGORY_TEXT 24

typedef struct {
    char original[NLP_TOKEN_TEXT];
    char normalized[NLP_TOKEN_TEXT];
    char category[NLP_CATEGORY_TEXT];
    char lemma[NLP_TOKEN_TEXT];
    char morphology[NLP_CATEGORY_TEXT];
    char grammar_symbol[NLP_CATEGORY_TEXT];
    bool whitespace;
} NlpToken;

typedef struct {
    NlpToken tokens[NLP_MAX_TOKENS];
    size_t count;
    char error[128];
} NlpDocument;

/* Tokenize, normalize, classify, and apply the sample's suffix rules. */
bool nlp_analyze(const char *input, NlpDocument *document);

#endif
