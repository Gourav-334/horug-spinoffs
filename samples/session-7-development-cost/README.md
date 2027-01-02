# Session 7: AI development cost evaluation

This directory provides a paired experiment runner, a six-category by six-
operation task catalog, neutral correctness-vector examples, raw-result
schema, and report generator. It does not run a model or infer provider usage.
Token counts, reasoning tokens, API cost, model calls, and agent tool calls stay
`null`/unavailable until supplied by an authoritative agent or provider export.

No benchmark trial or cost-reduction result has been collected in this sample.
Do not treat the example fixtures or runner self-tests as development trials.

## What is controlled

The task catalog pairs conventional C approaches with HORUG plus its necessary
C integration for symbolic reasoning, NLP, control, NPCs, intent recognition,
and extraction. Every category has predeclared initial, feature, behavior
change, bug fix, refactor, and rule/transition extension prompts. Track order
can be fixed or randomized with a recorded seed.

Before trials, prepare independent conventional and HORUG starter workspaces
from a registered fixture pair. The two trees must represent equivalent
starting behavior. Freeze each operation’s task prompt, acceptance oracle,
model/version, reasoning budget, tool permissions, environment, and docs access
before either track runs. Use the exact same independent oracle for both tracks;
the two test command wrappers may differ only to build/run their corresponding
adapter. Hash the task and oracle files into the experiment configuration.
Repeat trials on fresh copies of the same paired starter fixtures.

Generate the task and oracle hashes with the harness, then place those exact
values in the experiment config. `execute` recomputes and checks them before
either track is launched, and copies the frozen oracle into the run artifacts.

```sh
python3 runner.py fingerprint --task control.initial \
  --oracle-file oracles/control.initial.json
```

`oracles/*.json` supplies an adapter contract and representative initial-task
vectors. `oracle.py` runs a track adapter with `--case-json PATH` and checks
expected JSON fields. `$contains` checks for expected array members while
allowing additional reported fields. Extend and freeze the oracle for every
feature, behavior-change, bug-fix, refactor, and rule-extension task before
using that task in an experiment. These vectors are test scaffolding, not a
complete correctness suite for the six applications.

## Run a paired trial

Each agent command must be a wrapper for the supported coding agent. It receives
`HORUG_COSTBENCH_PROMPT_FILE` and `HORUG_COSTBENCH_PROMPT`; the wrapper should
run the agent in the supplied workspace and preserve its own provider telemetry
outside this harness. Commands can be provided as JSON argv arrays so no shell
interpolation is involved. For example:

```sh
python3 runner.py execute \
  --task control.bug-fix --trial 1 --order random --random-seed 17 \
  --workspace-conventional /study/trial-01/conventional \
  --workspace-horug /study/trial-01/horug \
  --agent-conventional '["/study/wrappers/run-agent"]' \
  --agent-horug '["/study/wrappers/run-agent"]' \
  --test-conventional '["python3","/study/acceptance/run_control_oracle.py","--track","conventional"]' \
  --test-horug '["python3","/study/acceptance/run_control_oracle.py","--track","horug"]' \
  --config experiment_config.json \
  --oracle-file /study/acceptance/control-bug-fix.json \
  --output raw/results.jsonl --artifacts raw/artifacts
```

The test wrappers must invoke the same frozen oracle hash. Store the wrapper
source and environment lockfile beside the run configuration. The runner
captures command duration, exit status, logs, workspace fingerprints, changed
file count, and changed source-line count. The agent wrapper can separately
export telemetry in the shape of `telemetry.example.json`; pass it with
`--telemetry`. Missing measurements remain unavailable.

Run the neutral oracle directly with an adapter:

```sh
python3 oracle.py --fixture oracles/extraction.initial.json \
  --command-json '["/study/adapters/extractor"]'
```

Adapters must emit one JSON object on stdout for each input case and return
zero only when the case executes successfully. Freeze task-specific expected
records independently of both implementations. For stateful tasks, the adapter
must reset state before each case or the oracle must describe a sequence as a
single case.

## Reports and interpretation

```sh
python3 runner.py report --input raw/results.jsonl --output report.json
python3 -m unittest discover -s tests -v
```

The report includes acceptance pass rate and paired metric summaries. A token
or price comparison contributes only when both tracks passed their functional
tests and both telemetry values were provided. Net tokens are the sum of
conventional minus HORUG tokens; per-pair relative reduction follows
`(conventional - HORUG) / conventional * 100`. If baseline is zero the relative
reduction is undefined. A percentile bootstrap interval is emitted only with
at least two successful paired observations for that metric. Small samples
should be described as exploratory.

Task completion time is agent-wrapper wall time unless authoritative telemetry
overrides it. Runtime latency and peak memory are separate application metrics
and must be supplied by the frozen runtime benchmark; this runner does not
confuse agent time with program performance. Handwritten and generated line
counts also require a documented, consistent attribution method. The runner’s
changed-line count is only a code-volume measure and does not classify authorship.

This repository does not include proprietary model credentials, all six pairs
of conventional starter applications, or a live telemetry connector. As a
result, it cannot establish whether EFLAM saves development cost yet. Likely
disadvantages to test explicitly include the need to learn and supply HORUG
documentation, the C adapter and integration code, runtime replay overhead,
and categories whose behavior is more naturally expressed as ordinary C.
Report failures and extra integration effort alongside any successful savings;
no cost-reduction claim is warranted until replicated, equivalent successful
trials are measured.
