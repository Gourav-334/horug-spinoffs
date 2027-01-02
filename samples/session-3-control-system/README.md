# Session 3: Decision and control systems

This is a simulated equipment controller. HORUG's `equipment_controller.horg`
defines the legal event transitions. C handles interactive input, state and
transition actions, status reporting, restart behavior, and event history. No
real equipment is connected or controlled; this is not a certified
safety-critical controller.

## Build and run

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/equipment_controller
./build/equipment_controller --interactive
```

The default run demonstrates initialization, running, a fault, recovery, and
return to ready. Interactive mode accepts `START`, `INITIALIZATION_COMPLETE`,
`RUN`, `PAUSE`, `RESUME`, `FAULT_DETECTED`, `RESET`, and `STOP`. `RESTART`
clears the event history and returns to `IDLE`; `QUIT` exits.

## Transition policy and actions

Legal transitions are declared in the `.horg` file. Any known event without a
transition from the current state is rejected, leaves the state unchanged, and
is not added to the event history. Unknown event names are also rejected.
`SHUTDOWN` is terminal. A restart is a host command that starts a fresh
simulation at `IDLE`; it is not an equipment event.

The bounded replay implementation lives in `samples/common/horug_sequence.c`
so other samples can reuse the same persistent host-side event history.

After HORUG accepts an event, C runs the associated simulated transition
action and state-entry action, then records the new state. Fault events enter
`FAULT` from `INITIALIZING`, `READY`, `RUNNING`, `PAUSED`, or `RECOVERY`.
`RESET` moves `FAULT` to `RECOVERY`; a later
`INITIALIZATION_COMPLETE` returns recovery to `READY`.

## HORUG execution context

The checked HORUG API exposes `horug_str_test`, which starts each call at the
machine's configured start state. It does not expose a persistent machine
context or one-event step function. The smallest backward-compatible API
extension would add a context holding a machine reference and current state,
plus a step function that reuses HORUG's transition implementation while
leaving `horug_str_test` unchanged.

This bounded reference sample does not fork or modify HORUG. On each proposed
event, it replays the accepted event sequence plus that event through
`horug_str_test`, and commits only when the full sequence traverses. This is
O(n²) total transition work over n accepted events. The sample caps history at
128 events (at most 8,256 replayed event steps before restart), which keeps the
interactive demonstration small. The C switch-case implementation is a
separate comparison used by automated tests; it does not decide transitions
in interactive mode.

## Verification

`--self-test` exercises all 18 legal edges, invalid events from `IDLE` and
`SHUTDOWN`, and restart clearing the event history. `--determinism-test` runs
the same fault and recovery sequence twice and compares the final state and
execution trace. Both tests also compare the accepted path with a conventional
C switch-case state machine.
