# HORUG spin-offs

Presentation-ready examples showing how to use EFLAM's HORUG runtime together
with C. Each session's sample is kept under `samples/`.

## Quick start on Ubuntu

```sh
sudo apt-get update
sudo apt-get install -y build-essential cmake git python3
git clone --recurse-submodules https://github.com/Gourav-334/horug-spinoffs.git
cd horug-spinoffs
./samples/run_all.sh
./samples/session-3-control-system/build/equipment_controller --determinism-test
```

If the repository was cloned without submodules, run
`git submodule update --init --recursive` before building. CMake and a C11
compiler are required for Sessions 1–6. Session 7 requires Python 3 and uses
only its standard library.

See [the architecture and capability matrix](samples/ARCHITECTURE_AND_CAPABILITIES.md)
for the division between HORUG transitions and C host logic, limitations, and
instructions for adding another sample. See the [Session 8 engineering
report](samples/SESSION_8_ENGINEERING_REPORT.md) for test results and remaining
research gaps.

## Session 1: Symbolic AI and rule-based reasoning

The device-diagnostics sample uses HORUG v1.1.4 to control a finite sequence of
diagnostic stages. C implements explicit predicate semantics, facts, ordered
rules, derived conclusions, and the explanation trace.

Build, test, and run it from the sample directory:

```sh
cd samples/session-1-symbolic-diagnostics
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/symbolic_diagnostics --case configuration-failure --check-determinism
```

See [the sample guide](samples/session-1-symbolic-diagnostics/README.md) for
the predicate semantics, conflict policy, and comparison with the C reference
controller.

## Session 2: Natural language processing

The NLP sample tokenizes and classifies a controlled English subset in C, then
uses HORUG v1.1.4 to recognize four finite sentence patterns. It includes a
documented valid and invalid corpus and a conventional C pattern recognizer
for comparison. See [the NLP sample guide](samples/session-2-natural-language/README.md).

## Session 3: Decision and control systems

The equipment controller puts legal event transitions in HORUG and host
actions in C. It includes interactive simulation, fault recovery, invalid
event handling, replay and stepping trade-off notes, and a switch-case
reference. See [the controller sample guide](samples/session-3-control-system/README.md).

## Session 4: Game NPC behavioural engine

Three data-driven NPC archetypes use shared per-archetype HORUG machines and
independent instance histories. C provides the terminal world simulation,
dialogue, inventory and quest conditions. See [the NPC sample guide](samples/session-4-npc-behaviour/README.md).

## Session 5: Intent recognition

The intent router reuses the C tokenizer from Session 2 and shared HORUG replay
infrastructure, recognizes a controlled command set, and returns structured
results without executing them. See [the intent sample guide](samples/session-5-intent-recognition/README.md).

## Session 6: Information extraction

The log extractor uses C to select candidate spans and validate entity values,
then routes each candidate through declarative HORUG patterns. It returns JSON
with original byte offsets and an explainable transition trace, and includes an
annotated corpus and a conventional C pattern reference. See [the extraction
sample guide](samples/session-6-information-extraction/README.md).

## Session 7: AI development cost evaluation

The research harness pairs conventional and HORUG task prompts across six
benchmark categories and six change types. It records raw artifacts, measured
runner data, optional provider telemetry, and reports only successful paired
comparisons. No model trials or cost-reduction claims are included. See [the
research harness guide](samples/session-7-development-cost/README.md).
