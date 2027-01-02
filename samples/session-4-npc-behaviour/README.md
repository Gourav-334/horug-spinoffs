# Session 4: Game NPC behavioural engine

This terminal game-world sample uses three HORUG machines for guard, merchant,
and quest-giver behaviour. C supplies world and inventory data, event creation,
condition checks, movement simulation, dialogue, and quest bookkeeping. The
sample requires no graphics engine or LLM.

## Build and run

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/npc_world
./build/npc_world --interactive
```

Interactive commands are `LIST`, `STATUS`, `INTERACT <npc-id> <action>`,
`RESTART <npc-id>`, and `QUIT`. The demo includes `guard-1` and `guard-2`,
which share one guard machine but have independent histories and states. The
merchant examples show a funded purchase and an out-of-stock refusal. The
quest giver offers, starts, completes, and rewards one quest.

## Behaviour and dialogue

Each archetype's legal state transitions are defined in its `.horg` file.
Actions are committed only after HORUG accepts the event. C then updates host
data and prints dialogue for the resulting state, keeping dialogue and
behaviour synchronized. The merchant's C condition check chooses
`PURCHASE_SUCCESS` or `INSUFFICIENT_FUNDS` from player gold and stock. Quest
events update C-owned accepted, started, objective, and reward flags.

An event with no transition is rejected without changing that NPC's state or
history. NPC instances keep separate histories, stock, and quest flags. A
machine is loaded once per archetype and shared read-only by its instances;
each execution call receives a fresh local HORUG log.

`RESTART <npc-id>` clears only that NPC's transition history and quest flags.
Player currency and merchant stock remain as world data.

## Reusing Session 3 execution

`samples/common/horug_sequence.c` is the host-side replay helper extracted
from Session 3 and used by both Session 3 and Session 4. HORUG v1.1.4 starts
each `horug_str_test` call at the machine's start state and has no persistent
step context. The helper therefore replays one NPC's accepted event history
plus the proposed event and commits only a complete path. This preserves
HORUG as the transition engine without adding a second interpreter. Work is
O(n²) over n events; histories are capped at 128 events, or at most 8,256
replayed event steps before an NPC restart.

The automated C reference table is a comparison only. Interactive decisions
use the HORUG result. The self-test covers all three archetypes, isolation
between shared-machine guard instances, inventory and quest branches, and
agreement with the hand-coded reference transitions. The determinism test
runs the same scenario twice and compares states, histories, and traces.
