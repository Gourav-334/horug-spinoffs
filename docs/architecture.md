# HORUG application architecture

## Scope and audited baseline

This repository began as a sample-project shell with no HORUG dependency,
build system, or examples. EFLAM is pinned as the `third_party/eflam`
submodule at commit `fd05499761d0ed7f3f085e312d24e77808b3733a`
(`horug-v1.0.3`). The audit covers that exact commit.

The C HORUG implementation loads `.eflam` definitions with `horug_create`,
runs a complete array of symbol strings with `horug_str_test`, returns the
final `horug_state *`, and releases a machine with `horug_erase`. States hold
start/accept flags, exact string-symbol transitions, and an optional `@`
fallback. A returned state is accepting when
`state->type[ACCEPT_STATE]` is true. Callers provide token boundaries; HORUG
does not tokenize raw text.

## Capability matrix

| Capability | Classification | Evidence / boundary |
|---|---|---|
| State definitions, start/accept types, exact symbol transitions, `@` fallback | Native HORUG | Parser and state/map structures in `third_party/eflam/c/src/horug` |
| Full-sequence deterministic execution and final-state result | Native HORUG | `horug_str_test` |
| Host actions selected from final state or observed symbols | HORUG + C | Application dispatch; no callback API is exposed |
| Tokenization, lexical dictionaries, parameter capture, fact storage, simulation | Host-language functionality | Not represented by the string-symbol transition API |
| Incremental/step execution with retained context | Not exposed | `horug_str_test` starts at the configured start state each call |
| Recursive grammar / general CFG parsing | Not demonstrated by this runtime | Runtime is a finite state map with deterministic symbol lookup |
| Safe reusable execution trace | Still unsafe in v1.0.3 | Destination-state log buffers are sized from the previous state's name; append also overwrites the log head |
| Reliable definition loading | Still unsafe in v1.0.3 | Spare file-buffer byte is not initialized to NUL; parser status `0` is rejected as failure |

## Runtime findings

`horug_create` mutates a caller-owned `horug`; initialize it as
`{.start_state = -1, .total_states = 0, .states = NULL}`. It owns and releases
state names, transitions, and the state array. v1.0.3 correctly clears the
`states` pointer during teardown.

The EFLAM `horug_create` loader now allocates `bytes + 1`, but does not write
`buff[bytes] = '\0'` before `horug_byte_proc` calls `strlen`. It also checks
`final_state == false`; a valid definition ending with parser status `0` is
therefore rejected. A temporary valid-definition run returned `false` while
leaving its two-state machine loaded. This return path also skips `free(buff)`
and `fclose(fptr)`. The shared adapter avoids that loader and reads each file
into a checked, explicitly NUL-terminated buffer before calling the same
`horug_byte_proc` parser. It distinguishes parse failure from valid status 0
using the machine state that the parser creates or erases.

The parser's state initialization does not set `map.total_nodes`, but the
upstream `horug_add_sym` reads it before adding a transition. It also does not
initialize a new node's `next` pointer. The build substitutes a small
compatibility implementation that initializes empty maps and terminates each
node. The adapter then normalizes map counts after parsing. This is a local
integration fix; no EFLAM submodule source is modified.

In `horug_str_test`, ordinary and fallback transition logging allocate the
destination state's `cur_state` buffer using the previous state's name length,
then copy the destination name. Long destination names can overflow. The
adapter rejects definitions where any transition grows the state-name length.
It starts each run with an empty log, so the append path that overwrites
`log_tape->head` is not used. It frees the public log nodes and fields through
the current structs; the planned upstream cleanup API can replace this when
available.

The loader source changed in v1.0.3, but `c/lib/libhorug.a` and
`c/obj/horug_create.o` did not change in that tag. The root CMake build compiles
the pinned sources instead of linking that stale archive. It substitutes only
the transition-map insertion helper described above.

## Integration direction

Use the actual EFLAM runtime as the state-transition engine. Keep input
preparation, domain facts, parameter extraction, and host actions in C where
HORUG's symbol-transition model does not represent them. The submodule pins the
dependency, but EFLAM has no maintained root CMake/Make target. Its
`c/script/comp_horug.sh` contains relative compiler commands; build from source
instead of assuming the committed archive contains the current source changes.

`horug_str_test` accepts NUL-terminated C strings, not bytes or Unicode code
points. Each call restarts from the machine's start state; there is no
persistent incremental execution context.
