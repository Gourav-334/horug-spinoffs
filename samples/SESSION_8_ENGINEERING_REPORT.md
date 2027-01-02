# Session 8: final engineering report

## Summary

Sessions 1–6 compile and call the existing HORUG C runtime pinned at
`horug-v1.1.4`. They use `.horg` definitions for finite symbol transitions.
The surrounding C code owns domain logic and input/output work described in
[the capability matrix](ARCHITECTURE_AND_CAPABILITIES.md). Session 7 is the
paired research harness; it does not claim to run HORUG or measure AI cost by
itself.

No HORUG public API or grammar changes were made. The existing semantics in
`third_party/eflam/c/docs/c_man.md` therefore needed no change. There are no
new engine compatibility implications. `samples/common/horug_sequence.c` is
sample-local glue for bounded complete-sequence replay, not a new runtime API.

## Files added or updated for final integration

- Root `README.md`: Ubuntu clone/build quick start, sample overview, and links
  to architecture and research documentation.
- `samples/README.md`: Session 7 research-harness note.
- `samples/run_all.sh`: builds and tests Sessions 1–6 and smoke-checks Session 7.
- `samples/check_reproducibility.py`: compares ten repeated outputs for one
  representative run of each application. It ignores Session 1's variable
  microbenchmark timing line while comparing the functional trace.
- `samples/.gitignore`: excludes generated CMake builds, Python caches, and
  future raw benchmark results.
- `samples/ARCHITECTURE_AND_CAPABILITIES.md`: architecture diagram, capability
  matrix, extension inventory, limits, and contributor guide.
- `samples/session-7-development-cost/`: paired runner, task catalog, report
  schema, hash checks, telemetry template, oracle runner/vectors, and tests.
- `samples/SESSION_8_ENGINEERING_REPORT.md`: this report.

The application source and `.horg` definitions from Sessions 1–6 were reviewed
and built. They were not rewritten in this integration pass.

## Validation performed

- Normal configure/build/CTest for Sessions 1–6: **22/22 tests passed**.
- AddressSanitizer, leak detection, and UndefinedBehaviorSanitizer configure,
  build, and CTest for Sessions 1–6: **22/22 tests passed**.
- Session 7 standard-library unittest suite: **5/5 passed**.
- Repeated execution check: six applications, ten runs each; **60/60 outputs
  stable** after excluding Session 1's intentionally variable timing line.
- `samples/run_all.sh`: completed the combined build, test, repeated-execution,
  and Session 7 harness smoke checks.
- HORUG submodule revision verified as `horug-v1.1.4`.

These tests validate the current examples. They do not establish correctness
for unrestricted domains or production deployments.

## Public APIs and grammar changes

None. The sample helper does not modify or extend the HORUG public interface.
No unsupported capture-group, recursive grammar, predicate, persistent-step,
or source-offset feature is introduced. No `c/docs/c_man.md` changes were
needed.

## Demonstrated capabilities

- Finite rule-stage routing around a C symbolic inference engine.
- Finite grammar-pattern recognition with a C tokenizer and lexicon.
- Declarative event/state paths for equipment and NPC simulations.
- Intent-pattern recognition over shared NLP tokenization.
- HORUG checking of C-selected entity and field symbol sequences.
- Transition traces, negative cases, and deterministic repeated application
  outputs for the included examples.

## Measurements and claims

Session 1 and Session 6 print local, in-process measurements. They are
machine- and corpus-specific and are not comparisons of AI development cost.
Session 7 has recorded **zero** model trials. Its example oracle files cover
representative initial tasks only. It still needs operation-specific frozen
oracles, conventional/HORUG paired starter repositories, supported agent
wrappers, and authoritative telemetry before it can produce a research result.

Do not claim that HORUG alone performs symbolic inference, general NLP,
information extraction, or application actions. Do not claim EFLAM lowers
LLM tokens, development time, API spend, runtime, or memory based on this
repository. Those remain questions for controlled paired experiments.

## Outstanding issues

- Session 7 does not include all 36 task-specific acceptance fixtures or
  conventional starter implementations. Study operators must prepare and hash
  those materials before trial execution.
- The current CTest suites are per-sample. `run_all.sh` is a combined build and
  validation entry point, not a cross-application runtime integration test.
- Session 3 and Session 4 use bounded history replay because HORUG has no
  persistent/incremental stepping API in this pinned revision.
- The supported NLP and extraction subsets are intentionally narrow; their
  guides document those boundaries.
