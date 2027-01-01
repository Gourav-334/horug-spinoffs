# Session 0 handoff

## Completed

- Added EFLAM as `third_party/eflam`, pinned to
  `fd05499761d0ed7f3f085e312d24e77808b3733a` (`horug-v1.0.3`).
- Audited the pinned C API, parser, runner, logging, and machine teardown.
- Recorded capabilities, integration boundaries, and current defects in
  [architecture.md](architecture.md).
- Added a source-based CMake build, a shared app adapter, a HORUG `.eflam`
  controller example, JSON trace output, and positive/negative CTest cases.
- Ran a temporary valid-definition check against v1.0.3 source. `horug_create`
  returned false while leaving a two-state machine loaded, because parser
  status `0` is valid but treated as failure.

## Current findings

1. v1.0.3's `horug_create` has the unterminated-buffer and parser-status defects
   described in [architecture.md](architecture.md). The adapter avoids this
   path with checked file reads and calls `horug_byte_proc` directly.
2. v1.0.3 does not initialize `map.total_nodes` or a new map node's `next`
   pointer. The build uses a local insertion-helper compatibility replacement
   and normalizes map counts after parsing.
3. `horug_str_test` sizes destination-state log strings using the previous
   state's name length. The adapter rejects definitions where destination
   state names are longer, and it uses fresh logs plus local cleanup.
4. The upstream append path resets `log_tape->head`; the adapter avoids that
   path by creating a new log per execution.
5. The upstream public log cleanup API is expected in a later submodule update.
6. The v1.0.3 tag changes `horug_create.c` but leaves the committed static
   archive and object file unchanged. The root CMake build compiles source.

The broader HORUG regression suite remains tentative and is not a prerequisite
for developers using the runtime. The application CTest cases and ASan run
below verify this integration. No EFLAM files were modified, and nothing was
pushed.

## Verification results

- `cmake -S . -B build`: passed.
- `cmake --build build -j2`: passed.
- `ctest --test-dir build --output-on-failure`: 4/4 passed (accepted symbol,
  unknown symbol, malformed definition, and trace-unsafe state names).
- AddressSanitizer build and CTest with leak detection enabled: 4/4 passed.
- Manual example output for `GO`: accepted state `READY`, action
  `controller_event_accepted`, with `START -> READY` in the HORUG trace.

## Downstream interface

Applications can build on the verified whole-sequence API: provide a symbol
array, call `horug_str_test`, and inspect the returned state. Do not depend on
the trace list until its destination-string sizing and append behavior are
corrected; the foundation adapter contains checks around those current
limitations. Keep machine ownership explicit and build the pinned EFLAM source
rather than relying on the older checked-in archive.
