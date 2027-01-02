# Session 6: Information extraction

This sample extracts typed entities from whitespace-delimited system log text.
HORUG recognizes the declarative sequence of token classes for each candidate
(such as `IP_PART DOT IP_PART DOT IP_PART DOT IP_PART`). C selects candidate
spans, maps their characters to those classes, preserves source offsets, and
performs semantic validation. HORUG does not scan arbitrary input or provide
capture groups; the adapter makes those responsibilities explicit.

## Build and run

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/log_extractor --evaluate
./build/log_extractor --text '2026-12-31 10:30:00 ERROR service=database code=503 host=192.168.1.10'
```

Output is JSON. Spans use half-open byte offsets into the original UTF-8 input:
`start_byte` is included and `end_byte` is excluded. The sample’s token and
entity syntax is ASCII, while offsets remain correct for preceding multibyte
UTF-8 text because the scanner advances through bytes.

## Policies and limits

- Whitespace separates candidate tokens. A small set of surrounding punctuation
  is trimmed. The sample is for log-shaped text, not a general document parser.
- Multiple entities are retained in source order. Repeated key-value fields are
  retained independently; there is no last-value-wins map.
- Key-value entities contain the complete `key=value` span. Recognized values
  can also produce overlapping typed entities. For example, `host=192.0.2.1`
  produces both a key-value span and an IPv4 span. A `code=503` field produces
  key-value, error-code, and numeric entities by design.
- Syntactic candidates with invalid semantics remain in JSON with `valid:false`
  and a `validation_error`; they are not discarded. Malformed shapes such as
  `bad@host` do not produce an email entity.
- Supported emails are a deliberately small ASCII form with one domain dot.
  Dates use `YYYY-MM-DD`; times use `HH:MM:SS`; numbers are signed integers or
  decimals; IPv4 spans have four one-to-three-digit numeric parts. IPv4 octets
  are then checked against 0–255. Error codes are valid in the inclusive range
  100–599. Identifier detection is intentionally conservative: it requires an
  ASCII identifier containing `_`, `-`, or a digit, reducing ordinary-word
  false positives.
- Candidate boundaries and source spans come from C. HORUG logs record machine
  state and symbol transitions, but do not expose original input offsets. No
  capture-group syntax or runtime extension is claimed.

## Evaluation

`--evaluate` prints one JSON object per annotated document, followed by one
metrics object. The small built-in corpus covers valid and semantically invalid
dates, IPv4 addresses and error codes, nested/overlapping entities, repeated
fields, a negative document, and a multibyte UTF-8 prefix to exercise byte
offsets.

The score requires exact type/value/span/validity matches. Precision, recall,
and F1 therefore measure exact entity records and spans; normalization accuracy
is measured separately. The false-positive rate is document-level, based on the
number of entities emitted for wholly negative documents. The corpus is
illustrative rather than large enough for production-quality accuracy claims.
Throughput is a repeated in-process run over this corpus, and peak RSS is the
process high-water mark reported by Linux `getrusage`. Rule complexity is
reported as `.horg` byte size, state count, and transition count.

The C reference table independently lists equivalent symbol sequences and
entity types. Each HORUG-routed candidate is checked against it; disagreements
are included in the output and cause evaluation failure. This is a parity
check for the finite rules, not a claim that HORUG replaces the candidate
scanner or semantic validators.
