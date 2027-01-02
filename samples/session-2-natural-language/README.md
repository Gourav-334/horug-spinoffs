# Session 2: Natural language processing

This sample recognizes a small, documented English subset. HORUG checks the
finite sequence of lexical symbols and provides the transition trace. Reusable
C modules in `nlp.c` and `nlp.h` tokenize, normalize, classify, and derive
selected morphological forms. A conventional C pattern recognizer runs beside
HORUG so the two results can be compared for every input.

## Build and run

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/nlp_reference --corpus
./build/nlp_reference --text "Is the device connected?"
```

Output is one JSON object per input, with original and normalized tokens,
lexical categories, lemmas, morphology, grammar symbols, recognized pattern,
acceptance, C reference result, and HORUG execution trace.

## Supported grammar

| Pattern | POS sequence |
|---|---|
| Declarative, singular subject | `DET NOUN_SG VERB_3SG DET NOUN_SG PERIOD` |
| Declarative, progressive | `NOUN_PL AUX_PL VERB_ING PERIOD` |
| Imperative | `VERB_BASE DET NOUN_SG PERIOD` |
| Yes/no question | `AUX_SG DET NOUN_SG ADJ QUESTION_MARK` |

The valid corpus is `The player kicks the ball.`, `Open the door.`, `Is the`
`device connected?`, and `Players are running.` The invalid corpus includes a
subject/verb agreement mismatch, an unsupported adverb, a number in an
unsupported position, a question mark on a declarative, and an incomplete
sentence.

## Token, lexicon, and morphology policies

Whitespace runs are retained as tokens in the output and omitted from the
grammar stream. ASCII words and integer numbers are grouped; punctuation is
tokenized individually. Normalization lowercases ASCII words. The supported
lexicon is intentionally small: determiners `the`, `a`, `an`; nouns `player`,
`ball`, `door`, `device`; verbs `kick`, `open`, `run`, `connect`; auxiliary
forms `is`, `are`; and adjective/participle `connected`.

Exact dictionary entries take precedence. The implemented suffix rules cover
regular noun plural `-s`, third-person verb `-s`, verb gerund `-ing` (including
the doubled final consonant in `running`), and selected `-ed` participles. An
unknown word becomes `OTHER`; numbers and unsupported punctuation get their
own symbols. Those categories are not admitted by the grammar and cause a
clear rejection. There is no probabilistic disambiguation: dictionary and
suffix precedence determine the category.

HORUG recognizes only the finite patterns in `english_subset.horg`. The
implementation does not support recursive phrases, nested clauses,
unrestricted generation, or general context-free parsing. C owns token
boundaries, lexical lookup, morphology, and the structured output.

## Comparison and reuse

The C reference recognizer stores the same four POS patterns as explicit
arrays. The sample verifies that its result agrees with HORUG for all corpus
inputs. Pattern changes can be made in the `.horg` machine; lexical entries and
morphology changes belong in `nlp.c`. The `NlpDocument` and `NlpToken` types in
`nlp.h` are reusable by later intent-recognition and information-extraction
samples.
