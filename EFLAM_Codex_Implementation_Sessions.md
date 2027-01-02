# EFLAM — Codex Implementation Sessions

A staged implementation and experimental evaluation plan for extending EFLAM's Hybrid Of Regular & Unrestricted Grammar (HORUG) into seven application areas.

## References

- [EFLAM repository](https://github.com/iam-rishabh/eflam)
- [EFLAM C manual](https://github.com/iam-rishabh/eflam/blob/main/c/docs/c_man.md)

The C manual documents declarative state and transition definitions in `.horg` files, start and acceptance states, fallback transitions using `@`, the `horug_create` and `horug_str_test` integration functions, and execution logs for host-language computation. The manual was reviewed, but the complete source tree could not be retrieved when this plan was prepared. Codex must verify all APIs, semantics, and build instructions against the checked-out source.

## Implementation strategy

Use the existing HORUG engine as the shared computational foundation rather than building independent engines. Keep domain logic declarative where practical, and use C integration for data preparation, external actions, and computation not natively supported.

```mermaid
flowchart TD
    A[EFLAM / HORUG runtime] --> B[Shared application infrastructure]
    B --> C[Symbolic AI]
    B --> D[NLP]
    B --> E[Decision and control systems]
    E --> F[Game NPCs]
    D --> G[Intent recognition]
    D --> H[Information extraction]
    C --> I[Evaluation harness]
    D --> I
    E --> I
    F --> I
    G --> I
    H --> I
    I --> J[Integration and research validation]
```

## Roadmap

| Session | Implementation | Depends on |
|---|---|---|
| 0 | Architecture and foundational infrastructure | Existing EFLAM |
| 1 | Symbolic AI | 0 |
| 2 | Natural language processing | 0 |
| 3 | Decision and control systems | 0 |
| 4 | Game NPCs | 3 |
| 5 | Intent recognition | 0, 2 |
| 6 | Information extraction | 0, 2 |
| 7 | AI development cost reduction and benchmarks | 1–6 |
| 8 | Integration, validation and documentation | All sessions |

Run Session 0 first. Sessions 1, 2, and 3 can proceed independently after its integration. Run dependent sessions only once their prerequisites are available. Run Sessions 7 and 8 after the applications are implemented.

## Common instructions for every Codex session

Copy the following instructions into each Codex session before its individual prompt.

```text
You are a senior software engineer and researcher working on EFLAM.

Repository:
https://github.com/iam-rishabh/eflam

Mandatory reference:
c/docs/c_man.md

Before implementing anything:

1. Read the complete C manual, repository README, relevant source files,
   headers, tests, examples, and build configuration.
2. Inspect the actual HORUG parser, runtime, data structures, memory ownership,
   execution logs, and public APIs.
3. Understand the existing architecture and run the current tests to establish
   a baseline.
4. Treat the source code as authoritative whenever documentation is ambiguous.
5. Read the handoff documents and inspect the validated work from any prerequisite
   sessions.

Implementation principles:

- Use the existing HORUG engine as the computational foundation.
- Express domain-specific states and transitions in .horg files wherever practical.
- Use C for input preparation, state-associated computation, external actions,
  output formatting, and integration.
- Do not implement a second state-machine engine that bypasses HORUG.
- Preserve backward compatibility.
- Do not introduce unsupported grammar syntax or invent existing API functions.
- Introduce new runtime capabilities only when justified by a concrete limitation,
  with regression tests and documentation.
- Avoid unnecessary dependencies and architectural complexity.
- Clearly distinguish existing HORUG capabilities from new host-language functionality.
- Do not claim computational expressiveness beyond what can be demonstrated.

Each session must deliver:

- Working implementation
- Executable examples
- Automated tests with positive, negative, and edge cases
- Reproducible build and execution instructions
- Documentation explaining HORUG's contribution
- A conventional implementation baseline wherever meaningful
- Known limitations
- A summary of modified files and actual test results
- A handoff that records prerequisites, interfaces, and outstanding issues

Do not stop at creating a plan. Implement, execute, test, and verify the requested
functionality. Report any blocked or unverified work honestly.

Do not push changes to the remote repository without explicit authorization.
```

---

## Session 0 — Architecture and foundation

**Objective:** Establish a coherent architecture without unnecessarily modifying the core engine.

```text
Implement the foundational application infrastructure for extending EFLAM's
HORUG into multiple computational domains.

Begin with a complete architectural audit of the existing C implementation.

Determine:

- Supported grammar and transition semantics
- Input symbol representation and tokenization responsibilities
- Machine initialization and lifecycle
- Execution and acceptance semantics
- State and transition logging capabilities
- Error handling and memory ownership
- Support for repeated or incremental execution
- Current test coverage and performance characteristics

Create a capability matrix categorizing functionality as:

1. Already supported natively by HORUG
2. Achievable through HORUG and C integration
3. Requiring an actual engine extension
4. Not currently supported

Design and implement a minimal shared application layer, where existing
abstractions are insufficient, for:

- Loading .horg machine definitions
- Preparing input symbol sequences
- Executing machines
- Reading acceptance and execution results
- Connecting recognized states or transitions to host-language actions
- Managing machine and log resources
- Supporting reusable automated tests

Establish a consistent repository structure for application examples, test
fixtures, benchmarks, and documentation, following existing project conventions.

Add a minimal end-to-end example demonstrating:

Input -> Symbol sequence -> HORUG -> Execution trace -> Host action -> Structured result

Acceptance criteria:

- Existing builds and tests remain functional.
- New examples execute using the real HORUG runtime.
- Invalid definitions and invalid inputs are handled predictably.
- Memory and resource ownership are documented and tested.
- Shared infrastructure can be reused by subsequent application sessions.

Deliver an architecture document and an implementation handoff for the
remaining sessions.
```

---

## Session 1 — Symbolic AI and rule-based reasoning

**Objective:** Demonstrate deterministic, explainable reasoning over explicit facts and rules.

```text
Implement a symbolic AI reference application using EFLAM's HORUG as the
rule-sequence recognition and control mechanism.

Build a small explainable expert system supporting:

- Symbolic facts
- Predicates with explicitly defined semantics
- IF-THEN rules
- Rule conditions
- Deterministic rule evaluation
- Derived conclusions
- Explainable inference traces

Use a device-diagnostics knowledge base as the primary demonstration.

Example facts:
device_has_power
network_unreachable
local_interface_active
gateway_unreachable

Example conclusion:
potential_network_configuration_failure

Represent finite rule-evaluation paths, decision ordering, or reasoning stages
in .horg definitions.

Implement fact storage, predicate evaluation, and derived-fact management in C
where they are not natively supported by HORUG.

If implementing forward chaining, include:

- A documented conflict-resolution strategy
- Duplicate-fact prevention
- Cycle detection or bounded iteration
- Termination conditions

Add an execution trace explaining which facts were observed, which rules fired,
and how each conclusion was reached.

Do not claim that HORUG alone performs arbitrary symbolic inference if inference
is implemented in the host language.

Compare against an equivalent conventional C rule engine.

Measure:

- Correctness
- Determinism
- Rule-definition size
- Maintainability when adding rules
- Execution time
- Trace explainability

Acceptance criteria:

- Multi-step rule evaluation produces expected conclusions.
- Missing or contradictory facts are handled explicitly.
- Identical inputs produce identical outputs and traces.
- Rules and reasoning paths can be modified through .horg definitions
  where applicable.
- The application genuinely invokes the HORUG runtime.
```

---

## Session 2 — Natural language processing

**Objective:** Demonstrate grammar recognition, lexical analysis, and parsing for a controlled subset of natural language.

```text
Implement a deterministic natural language processing reference application
powered by EFLAM HORUG.

Focus on a clearly defined subset of English instead of attempting unrestricted
natural language understanding.

Implement four components:

1. Tokenization
   - Words
   - Numbers
   - Whitespace
   - Punctuation

2. Lexical classification
   - Nouns
   - Verbs
   - Adjectives
   - Determiners
   - Other explicitly supported categories

3. Grammatical recognition
   - Simple declarative sentences
   - Questions
   - Imperative commands
   - Selected invalid sentence structures

4. Basic morphological analysis
   - Regular plurals
   - Selected verb inflections
   - Explicitly documented suffix patterns

Use .horg machines for recognition tasks that fit the existing execution model.

Use host-language adapters for lexical dictionaries, normalization, token
boundaries, and construction of structured results where needed.

Example inputs:

"The player kicks the ball."
"Open the door."
"Is the device connected?"
"Players are running."

Produce structured outputs containing:

- Original tokens
- Normalized tokens
- Lexical categories
- Recognized grammatical pattern
- Acceptance status
- Execution trace

Support clear rejection when an input falls outside the supported grammar.

Investigate whether recursive structures, nested clauses, or unrestricted grammar
generation are actually supported by the current engine.

Do not present finite-state recognition as equivalent to a general
context-free parser.

Compare with a conventional C tokenizer and pattern recognizer.

Acceptance criteria:

- A documented corpus of valid and invalid sentences passes.
- Ambiguous and unsupported inputs have explicit policies.
- Grammar patterns can be changed through .horg definitions.
- NLP components can be reused by the intent-recognition and
  information-extraction applications.
```

---

## Session 3 — Decision and control systems

**Objective:** Demonstrate deterministic, event-driven control using a simulated equipment controller.

```text
Implement a reusable deterministic decision and control system demonstration
using EFLAM HORUG.

Build a simulated equipment controller with the following states:

- IDLE
- INITIALIZING
- READY
- RUNNING
- PAUSED
- FAULT
- RECOVERY
- SHUTDOWN

Support input events such as:

START
INITIALIZATION_COMPLETE
RUN
PAUSE
RESUME
FAULT_DETECTED
RESET
STOP

Define the controller's legal transitions in .horg files.

Use C to simulate equipment events, evaluate external conditions, execute
associated actions, and record system status.

Implement:

- Event-driven execution
- Deterministic state transitions
- Invalid-event handling
- Fault and recovery behavior
- State-associated host actions
- Transition-associated host actions where supported
- Execution logging
- Clearly defined restart behavior

Inspect whether the existing HORUG API supports persistent or incremental
machine execution.

If it does not, evaluate the smallest backward-compatible stepping or
execution-context extension. Do not create a separate transition interpreter
or inefficiently replay the entire event history without documenting the trade-off.

Provide a command-line interactive simulation and automated event-sequence tests.

Compare against a conventional C switch-case state machine.

Acceptance criteria:

- All legal transitions execute correctly.
- Illegal transitions follow an explicit rejection or fallback policy.
- Fault events reach the expected simulated fault state.
- Repeated event sequences produce identical results.
- Changes to transition topology can be made in .horg where possible.
- All controller behavior is tested without operating real equipment.

Document that this reference implementation is a simulation and is not a
certified safety-critical controller.
```

---

## Session 4 — Game NPC behavioural engine

**Objective:** Create data-driven NPC behaviour that developers can modify through EFLAM files.

```text
Implement an event-driven game NPC behaviour reference application using
EFLAM HORUG.

Create three NPC archetypes:

1. Guard
   - Idle
   - Patrol
   - Investigate
   - Alert
   - Pursue
   - Return

2. Merchant
   - Idle
   - Greet
   - Trade
   - Refuse
   - Farewell

3. Quest giver
   - Available
   - Offer quest
   - Quest accepted
   - In progress
   - Completed
   - Reward granted

Use .horg definitions to describe behaviour and dialogue state transitions.

Use host-language code for:

- NPC world context
- Event generation
- Inventory and quest data
- Condition evaluation
- Dialogue content
- Movement and action simulation

Support events such as player_approached, player_left, threat_detected,
quest_accepted, and objective_completed.

Reuse persistent-execution functionality from the decision and control
systems application.

Support multiple NPC instances with independent state and shared machine
definitions where the underlying runtime permits safe sharing.

Implement a lightweight terminal-based game-world simulator that allows users
to interact with NPCs without requiring a game engine.

Add branching dialogue, deterministic behaviour traces, and reproducible
interaction scenarios.

Compare with equivalent hand-coded NPC state logic.

Acceptance criteria:

- Each NPC archetype has a working .horg behaviour definition.
- NPC instances do not unintentionally share mutable state.
- NPC behaviour changes can be demonstrated by modifying .horg files.
- Invalid interactions follow explicit policies.
- Dialogue and behaviour remain synchronized.
- No graphics engine or LLM is required to run the demonstration.
```

---

## Session 5 — Intent recognition

**Objective:** Recognize predefined command intents without relying on an LLM for every request.

```text
Implement a deterministic intent recognition engine using EFLAM HORUG.

Build a controlled natural-language command router capable of recognizing
multiple phrasings of the same intent.

Support at least these intent categories:

- OPEN_APPLICATION
- GET_STATUS
- START_SERVICE
- STOP_SERVICE
- RESTART_SERVICE
- SEARCH
- GET_HELP
- UNKNOWN

Example inputs:

"start the service"
"please start the service"
"could you start the service"
"restart the database"
"show me the current status"

Reuse tokenization and normalization components from the NLP application
where appropriate.

Represent supported linguistic patterns and command structures in .horg
machine definitions.

Implement explicit policies for:

- Synonyms
- Optional words
- Word ordering
- Ambiguous matches
- Conflicting intents
- Unsupported commands
- Unexpected parameters

Use host-language code for parameter collection and intent-result formatting
as required.

Return structured output containing:

- Recognized intent
- Extracted parameters
- Matched rule or pattern
- Acceptance status
- Explanation trace

Do not present a rule-match score as calibrated probabilistic confidence.

Create a labeled dataset containing supported commands, paraphrases,
ambiguous inputs, malformed inputs, and out-of-scope requests.

Evaluate:

- Accuracy
- Macro precision, recall, and F1
- Unknown-intent detection
- False acceptance rate
- Recognition latency

Compare with an equivalent conventional pattern-matching implementation.

Ensure the demonstration only returns or simulates commands; do not execute
arbitrary system commands from user input.

Acceptance criterion:

Adding a new supported intent should primarily require adding its declarative
recognition rules, parameter mapping, and tests rather than rewriting the
recognition engine.
```

---

## Session 6 — Information extraction

**Objective:** Extract structured entities from unstructured and semi-structured text using declarative recognition rules.

```text
Implement a deterministic information extraction application using EFLAM HORUG.

Support recognition and extraction of explicitly defined entity types:

- Email addresses
- Dates and times
- IPv4 addresses
- Identifiers
- Error codes
- Log severity levels
- Numeric values
- Key-value fields

Start with system logs as the primary demonstration domain.

Example input:

2026-12-31 10:30:00 ERROR service=database code=503 host=192.168.1.10

Use .horg machine definitions for entity and field-pattern recognition.

Use C for:

- Input scanning
- Candidate-span selection
- Capturing original source offsets
- Value normalization
- Semantic validation
- Structured result generation

Investigate whether HORUG logs expose sufficient information for exact
match boundaries.

If they do not, implement a minimal adapter or justified backward-compatible
extension. Do not invent capture-group syntax without implementing and
testing its semantics.

Define explicit policies for:

- Overlapping matches
- Multiple entities in one document
- Repeated fields
- Malformed values
- Partial matches
- Boundary detection
- Byte offsets versus character offsets

Distinguish syntactic recognition from semantic validation. For example,
recognizing an IPv4-shaped string does not itself validate its numeric octets.

Add structured JSON or equivalent machine-readable output.

Create an annotated evaluation corpus containing expected entity types,
values, and source spans.

Compare against a conventional regular-expression or hand-coded extractor.

Measure:

- Exact-span precision, recall, and F1
- Value-normalization correctness
- False-positive rate
- Throughput
- Memory consumption
- Rule-definition complexity

Acceptance criteria:

- Multiple entities can be extracted from one input.
- Extracted values retain their original source positions.
- Invalid entities are not silently accepted as valid.
- Adding entity definitions does not require rewriting the general
  extraction pipeline.
- HORUG performs the documented recognition work.
```

---

## Session 7 — AI development cost reduction

**Objective:** Experimentally establish whether, when, and by how much EFLAM reduces AI-assisted software development costs.

```text
Build a reproducible research and evaluation harness to investigate whether
EFLAM HORUG reduces AI-assisted software development cost for rule-oriented
and state-oriented computational tasks.

Research question:

Can an AI coding agent implement, modify, and maintain equivalent computational
behavior with fewer tokens, less code, or lower development effort when using
EFLAM compared with conventional programming approaches?

Use reference tasks from:

- Symbolic AI
- NLP
- Decision and control systems
- NPC behaviour
- Intent recognition
- Information extraction

Create paired implementation tracks.

Track A:
Conventional implementation using idiomatic C, switch-case state machines,
pattern matching, or suitable conventional libraries.

Track B:
Equivalent implementation using EFLAM HORUG with required C integration.

Both tracks must satisfy the same independently defined functional specification
and acceptance tests.

Create tasks covering:

1. Initial implementation
2. Adding functionality
3. Modifying existing behavior
4. Fixing bugs
5. Refactoring
6. Extending rule or transition sets

Measure where supported by actual instrumentation:

- LLM input tokens
- LLM output tokens
- LLM reasoning tokens if separately reported
- Number of model calls
- Tool calls
- Retry attempts
- Task completion time
- Functional test pass rate
- Lines of handwritten and generated code
- Number of changed files
- Runtime latency
- Peak memory
- Actual API cost when available

Account for the cost of supplying EFLAM documentation, integration code,
and agent context.

Control for:

- Model and model version
- Reasoning budget
- Test suite
- Task specification
- Tool permissions
- Execution environment
- Starting repository state
- Context and documentation access
- Number of trials

Use multiple independent trials and randomize or counterbalance execution
order where practical.

Create an automated evaluation harness that stores raw results, task
artifacts, configuration, test outcomes, and machine-readable metrics.

Calculate summary statistics and uncertainty estimates where sample sizes permit.

Provide:

- Reproducible benchmark runner
- Task definitions
- Independent correctness tests
- Raw result schema
- Comparative reports
- Instructions for running with supported coding agents

Do not fabricate token counts, prices, benchmark runs, or performance results.

If live model execution or token telemetry is unavailable, implement the
harness and mark those measurements as unavailable until real experiments
can be conducted.

Explicitly identify tasks where EFLAM is less effective, more complex,
or more expensive than the conventional approach.

Only make cost-reduction claims supported by measured experimental results.
```

### Benchmark categories

| Benchmark | Conventional approach | EFLAM approach |
|---|---|---|
| Initial generation | Generate C logic | Generate .horg + C integration |
| Feature extension | Modify control-flow code | Modify declarative transitions |
| Debugging | Inspect branching logic | Inspect definitions and traces |
| Rule changes | Modify implementation | Modify rule definitions |
| Code reuse | Extract common functions | Reuse machines and adapters |
| Runtime | Native conventional logic | HORUG execution |

### Metrics

- Token reduction (%) = (baseline tokens - EFLAM tokens) / baseline tokens × 100.
- Net tokens saved = baseline total tokens - EFLAM total tokens.
- Relative cost reduction (%) = (baseline billed cost - EFLAM billed cost) / baseline billed cost × 100.
- Report correctness alongside cost; a cheaper failed implementation is not an equivalent successful implementation.
- Report runtime and memory trade-offs independently of development cost.
- Do not interpret hypothetical calculator values as real benchmark results.

---

## Session 8 — Final integration and research validation

```text
Perform the final integration, validation, and documentation pass for all
EFLAM HORUG application extensions.

Review the architecture and implementations produced by the preceding sessions.

Ensure that symbolic AI, NLP, decision and control systems, game NPCs,
intent recognition, and information extraction genuinely use the existing
HORUG runtime.

Identify and remove:

- Duplicate engines
- Unnecessary abstraction layers
- Duplicated tokenization logic
- Inconsistent execution interfaces
- Unused dependencies
- Unsupported claims
- Hard-coded benchmark results
- Undocumented grammar modifications

Consolidate shared infrastructure only where it improves maintainability.

Run:

- Existing repository tests
- Application unit tests
- Integration tests
- Negative-input tests
- Memory-safety checks using supported tooling
- Repeated-execution tests
- Benchmark smoke tests

Create an application capability matrix distinguishing:

- Native HORUG grammar and runtime capabilities
- Hybrid HORUG plus C capabilities
- Application-specific host logic
- Newly introduced engine extensions
- Known theoretical and practical limitations

Update repository documentation with:

- Application overview
- Architecture diagrams
- Build instructions
- Quick-start examples
- A guide for creating new applications
- Benchmark methodology
- Actual measured results, where available
- Current limitations and future research directions

Update c/docs/c_man.md only where verified implementation changes require it.
Preserve its original semantics and document any new public APIs or grammar
constructs.

Provide a final engineering report describing:

- Files changed
- Tests executed and results
- New public APIs
- Compatibility implications
- Outstanding issues
- Demonstrated capabilities
- Unsupported claims that should be avoided

Ensure a new contributor can clone the repository, build the examples, execute
all application demonstrations, and reproduce available benchmark results by
following the documented instructions.
```

---

## Recommended prioritization

These priorities are an initial architectural assessment, not measured repository findings.

| Application | Architectural fit | Priority |
|---|---|---|
| Decision and control systems | Very high | P0 |
| Game NPCs | Very high | P0 |
| Intent recognition | High | P0 |
| Information extraction | High | P1 |
| Symbolic AI | Conditional | P1 |
| General NLP | Conditional | P2 |
| AI development cost research | Cross-cutting | P0 |

## Long-term research positioning

> EFLAM: A compact, declarative computational framework for representing and executing deterministic, rule-driven behaviour across software and AI systems.

```mermaid
flowchart TD
    A[AI coding agent: interpret requirements] --> B[EFLAM definitions: states and rules]
    B --> C[HORUG runtime + C: deterministic execution and host actions]
    C --> D[Evaluation harness: correctness and efficiency]
    D --> E[Iterative improvement]
    E --> B
```

The central hypothesis is that AI-generated declarative behavioural definitions can reduce repeated implementation work for suitable domains. This is a research hypothesis, not an established performance claim. Validate it through the paired implementation experiments in Session 7.
