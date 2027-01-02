# HORUG samples: architecture and capability limits

## Application overview

Every application from Sessions 1–6 compiles the existing C HORUG runtime from
the `third_party/eflam` submodule. `.horg` files describe finite machine
transitions. C prepares inputs, chooses candidate symbols or events, calls the
runtime, and implements application-specific data and actions. Session 7 is a
research harness and does not itself use HORUG.

```mermaid
flowchart LR
    A[Application input] --> B[C adapter: tokenize, select events or spans]
    B --> C[.horg: finite symbol transitions]
    C --> D[Existing HORUG runtime]
    D --> E[C host logic: facts, actions, validation, results]
    E --> F[Trace and output]
    G[Session 7 paired runner] -. measures agent work and tests .-> H[Conventional and HORUG tracks]
    H -. optional telemetry .-> I[Research report]
```

## Capability matrix

| Sample | Native HORUG work | Hybrid HORUG + C | Host-language work | Engine/API extensions | Practical limits |
|---|---|---|---|---|---|
| Session 1: symbolic diagnostics | Routes finite diagnostic stages | HORUG stage control around a host inference loop | Fact store, predicates, ordered rules, conflict policy, derivation, cycle bound and explanation | None | HORUG does not implement arbitrary symbolic inference or predicate semantics |
| Session 2: NLP | Recognizes declared finite sentence patterns | C token classes feed finite HORUG grammar paths | Token boundaries, lexical dictionary, morphology, structured output | None | Small controlled English subset; no general CFG, recursive clauses, or unrestricted understanding |
| Session 3: control | Checks declared state/event transition paths | C replays event histories through HORUG and maps recognized paths to state/actions | Simulation context, action handling, invalid events, reset policy and logs | None | No persistent/incremental HORUG execution context; event replay is bounded and documented |
| Session 4: NPCs | Routes finite archetype behavior/dialogue transitions | Per-instance event histories use shared archetype definitions | World context, conditions, inventory/quest state, dialogue and actions | None | World logic and mutable instance state remain in C; no game-engine integration |
| Session 5: intents | Recognizes declared command-pattern paths | Uses Session 2 C tokenization and HORUG pattern routing | Normalization, parameter mapping, ambiguity policy and result output | None | Closed intent set; never executes arbitrary user-provided system commands |
| Session 6: extraction | Checks declared entity/field symbol sequences | C-selected candidates pass through HORUG before emission | Token scanning, candidate selection, source-byte spans, normalization, semantic validation and JSON | None | HORUG logs do not return source offsets or capture groups; extraction is a documented ASCII/log subset |
| Session 7: cost research | None | Compares task tracks that may use HORUG | Paired orchestration, tests, result storage and summaries | None | No live model connector or actual cost evidence; representative initial oracle vectors only |

## Existing HORUG capabilities used here

- `.horg` definitions contain named states, typed symbol transitions, start
  and accept state markers, and finite transition paths.
- The C runtime parses definitions and evaluates a supplied sequence of symbols
  while logging state/symbol transitions.
- Applications can inspect the resulting state and use transition logs for
  explanations.

## Capabilities these samples do not add

No public HORUG API or grammar construct was added. The shared
`samples/common/horug_sequence.c` is sample-local C glue around the existing
runtime API. The samples do not add capture groups, arbitrary predicates,
recursive grammar execution, candidate-span offsets, persistent machine
contexts, or rule-engine semantics to HORUG. Changes to those properties would
require separately reviewed runtime work and documentation in the submodule.

## Building and running

On Ubuntu, initialize the submodule and run the complete sample build and test
suite:

```sh
git submodule update --init --recursive
./samples/run_all.sh
```

Each sample has an independent CMake project and its own guide under
`samples/session-*`. Session 7 needs Python 3 and the standard library only.
The all-samples script builds Sessions 1–6, runs their CTest suites, then runs
the Session 7 harness self-tests and smoke checks. Sanitizer builds can be
reproduced with `-DCMAKE_C_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer'`
and `-DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'`.

## Creating another application

1. Create `samples/session-N-name/` with a CMake project and a `.horg` file.
2. Compile the existing HORUG C sources from `third_party/eflam`; do not write
   a parallel transition interpreter.
3. Keep host logic in C and state clearly which recognition/control work
   HORUG performs.
4. Reuse `samples/common/horug_sequence.c` only for bounded complete sequence
   replay. It is not a persistent execution interface.
5. Add positive, negative, repeated-execution, and determinism tests where
   applicable, then link the guide from the root README.
6. Document unsupported syntax and runtime limitations beside the example.

## Benchmark methodology and current evidence

Session 7 defines paired task categories and change types, counterbalanced
execution order, experiment controls, raw JSONL records, independent JSON
oracle vectors, optional provider telemetry and per-task reports. Run its
self-tests with `python3 -B -m unittest discover -s
samples/session-7-development-cost/tests -v`.

No AI development trials have been conducted. Token use, model calls, tool
calls, billed cost, handwritten/generated line attribution, and application
runtime/memory comparisons are unavailable. The runner's own wall-clock time
is agent-wrapper duration; it must not be represented as application latency.
The included initial-task oracle vectors are examples, not complete oracles
for every task variation. A study must freeze matching operation-specific
fixtures and prepare equivalent paired starter repositories before collecting
results. Do not claim EFLAM reduces development cost from these samples.

## Current limitations and research directions

- HORUG sequence replay is finite and complete-input oriented. Sessions 3 and
  4 replay bounded histories rather than incrementally stepping a persistent
  runtime machine.
- Session 2 recognizes only a small documented English subset.
- Session 6 performs candidate selection and semantic validation in C; the
  machine checks declared token-class paths and does not locate spans.
- Application comparisons are illustrative and use small, hand-authored
  corpora. They do not establish broad accuracy, speed, or maintainability
  advantages.
- Session 7 needs independently reviewed, task-specific acceptance fixtures,
  available agent wrappers and authoritative telemetry before it can answer
  the cost-reduction research question.

Potential future work includes a persistent stepping API proposal, larger
independently labeled corpora, controlled paired model trials, and measured
runtime/memory comparisons. These remain research directions, not existing
capabilities.
