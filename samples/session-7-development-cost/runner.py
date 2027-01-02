#!/usr/bin/env python3
"""Paired runner for externally instrumented AI development experiments."""

from __future__ import annotations

import argparse
import datetime as dt
import difflib
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import time
import uuid

ROOT = Path(__file__).resolve().parent
CATALOG = ROOT / "task_catalog.json"


def read_json(path: str | Path):
    with Path(path).open(encoding="utf-8") as stream:
        return json.load(stream)


def command_arg(value: str) -> list[str]:
    """Accept either a JSON argv array or a shell-like command string."""
    try:
        parsed = json.loads(value)
        if isinstance(parsed, list) and all(isinstance(x, str) for x in parsed):
            return parsed
    except json.JSONDecodeError:
        pass
    return shlex.split(value)


def run_command(argv: list[str], cwd: Path, prompt_path: Path, timeout: int):
    if not argv:
        return {"status": "not_configured", "duration_seconds": None}
    env = os.environ.copy()
    env["HORUG_COSTBENCH_PROMPT_FILE"] = str(prompt_path)
    env["HORUG_COSTBENCH_PROMPT"] = prompt_path.read_text(encoding="utf-8")
    begin = time.monotonic()
    try:
        result = subprocess.run(argv, cwd=cwd, env=env, text=True,
                                capture_output=True, timeout=timeout, check=False)
        duration = time.monotonic() - begin
        return {"status": "passed" if result.returncode == 0 else "failed",
                "return_code": result.returncode, "duration_seconds": duration,
                "stdout": result.stdout, "stderr": result.stderr}
    except subprocess.TimeoutExpired as exc:
        duration = time.monotonic() - begin
        return {"status": "timeout", "return_code": None,
                "duration_seconds": duration,
                "stdout": decode(exc.stdout), "stderr": decode(exc.stderr)}
    except OSError as exc:
        return {"status": "launch_error", "return_code": None,
                "duration_seconds": time.monotonic() - begin,
                "stdout": "", "stderr": str(exc)}


def decode(value):
    if value is None:
        return ""
    return value.decode(errors="replace") if isinstance(value, bytes) else value


def resolve_task(catalog, task_id):
    operation = next((item for item in catalog["operations"]
                      if task_id.endswith("." + item["id"])), None)
    category = next((item for item in catalog["categories"]
                     if task_id.startswith(item["id"] + ".")), None)
    return (category, operation) if category and operation else (None, None)


def task_hash(category, operation):
    shared = {"category_specification": category["specification"],
              "conventional_track_shape": category["conventional_shape"],
              "horug_track_shape": category["horug_shape"],
              "operation_prompt": operation["prompt"],
              "predeclared_variant": category["variants"][operation["id"]],
              "acceptance_oracle_contract": category["acceptance_oracle"]}
    encoded = json.dumps(shared, sort_keys=True, ensure_ascii=False,
                         separators=(",", ":")).encode("utf-8")
    return "sha256:" + hashlib.sha256(encoded).hexdigest()


def snapshot(workspace: Path):
    files = []
    for path in sorted(workspace.rglob("*")):
        if not path.is_file() or ".git" in path.parts:
            continue
        rel = path.relative_to(workspace).as_posix()
        data = path.read_bytes()
        files.append((rel, data))
    digest = hashlib.sha256()
    for rel, data in files:
        digest.update(rel.encode())
        digest.update(b"\0")
        digest.update(data)
        digest.update(b"\0")
    source = [(rel, data) for rel, data in files
              if Path(rel).suffix.lower() in {".c", ".h", ".horg", ".py", ".cpp", ".hpp"}]
    return {"sha256": digest.hexdigest(), "file_count": len(files),
            "source_file_count": len(source),
            "source_lines": sum(data.count(b"\n") + bool(data) for _, data in source),
            "_files": {rel: data for rel, data in files}}


def execute(args):
    catalog = read_json(args.catalog)
    category, operation = resolve_task(catalog, args.task)
    task = None
    if operation and category:
        task = {"id": args.task, "category": category["id"],
                "operation": operation["id"]}
    if task is None:
        raise SystemExit(f"unknown task id: {args.task}")
    config = read_json(args.config)
    validate_config(config)
    expected_task_hash = task_hash(category, operation)
    oracle_path = Path(args.oracle_file).resolve()
    oracle_hash = "sha256:" + hashlib.sha256(oracle_path.read_bytes()).hexdigest()
    if config["task_spec_hash"] != expected_task_hash:
        raise SystemExit(f"task_spec_hash mismatch; expected {expected_task_hash}")
    if config["acceptance_oracle_hash"] != oracle_hash:
        raise SystemExit(f"acceptance_oracle_hash mismatch; expected {oracle_hash}")
    telemetry = read_json(args.telemetry) if args.telemetry else {}
    order = ["conventional", "horug"]
    if args.order == "horug-first":
        order.reverse()
    elif args.order == "random":
        import random
        random.Random(args.random_seed).shuffle(order)
    run_id = str(uuid.uuid4())
    artifact_root = Path(args.artifacts).resolve() / run_id
    artifact_root.mkdir(parents=True, exist_ok=False)
    (artifact_root / "acceptance_oracle.json").write_bytes(oracle_path.read_bytes())
    workspaces = {"conventional": Path(args.workspace_conventional).resolve(),
                  "horug": Path(args.workspace_horug).resolve()}
    agent_argv = {"conventional": command_arg(args.agent_conventional),
                  "horug": command_arg(args.agent_horug)}
    tests = {"conventional": command_arg(args.test_conventional),
             "horug": command_arg(args.test_horug)}
    results = {}
    for track in order:
        workspace = workspaces[track]
        if not workspace.is_dir():
            raise SystemExit(f"workspace not found: {workspace}")
        before = snapshot(workspace)
        track_dir = artifact_root / track
        track_dir.mkdir()
        prompt_path = track_dir / "prompt.txt"
        track_shape = category["conventional_shape"] if track == "conventional" else category["horug_shape"]
        prompt = ("Track-specific approach: " + track_shape +
                  "\n\nCategory specification:\n" + category["specification"] +
                  "\n\nTask:\n" + operation["prompt"] +
                  "\n\nPredeclared task variant:\n" + category["variants"][operation["id"]] +
                  "\n\nAcceptance oracle:\n" + category["acceptance_oracle"] +
                  "\n\nConstraints: do not alter tests or claim unobserved metrics. Preserve the track's language and runtime requirements.")
        prompt_path.write_text(prompt, encoding="utf-8")
        agent = run_command(agent_argv[track], workspace, prompt_path, args.timeout)
        (track_dir / "agent.stdout.txt").write_text(agent.pop("stdout", ""), encoding="utf-8")
        (track_dir / "agent.stderr.txt").write_text(agent.pop("stderr", ""), encoding="utf-8")
        test = run_command(tests[track], workspace, prompt_path, args.timeout)
        (track_dir / "test.stdout.txt").write_text(test.pop("stdout", ""), encoding="utf-8")
        (track_dir / "test.stderr.txt").write_text(test.pop("stderr", ""), encoding="utf-8")
        after = snapshot(workspace)
        changed_names = {name for name in set(before["_files"]) | set(after["_files"])
                         if before["_files"].get(name) != after["_files"].get(name)}
        source_exts = {".c", ".h", ".horg", ".py", ".cpp", ".hpp"}
        changed_lines = 0
        for name in changed_names:
            if Path(name).suffix.lower() not in source_exts:
                continue
            old = before["_files"].get(name, b"").decode(errors="replace").splitlines()
            new = after["_files"].get(name, b"").decode(errors="replace").splitlines()
            changed_lines += sum((i2 - i1) + (j2 - j1)
                                 for op, i1, i2, j1, j2 in difflib.SequenceMatcher(
                                     a=old, b=new, autojunk=False).get_opcodes()
                                 if op in {"replace", "insert", "delete"})
        delta = {"changed_file_count": len(changed_names),
                 "changed_source_lines": changed_lines}
        for snap in (before, after):
            snap.pop("_files")
        results[track] = {
            "workspace_before": before, "workspace_after": after, **delta,
            "prompt_sha256": hashlib.sha256(prompt.encode("utf-8")).hexdigest(),
            "agent_command": agent_argv[track], "acceptance_command": tests[track],
            "agent": agent, "acceptance": test,
            "telemetry": telemetry.get(track, {}),
            "telemetry_status": "provided" if track in telemetry else "unavailable"}
    record = {
        "schema_version": 1, "run_id": run_id,
        "created_utc": dt.datetime.now(dt.timezone.utc).isoformat(),
        "task_id": task["id"], "category": task["category"],
        "operation": task["operation"], "trial": args.trial,
        "task_spec_hash": expected_task_hash, "acceptance_oracle_hash": oracle_hash,
        "execution_order": order, "random_seed": args.random_seed,
        "configuration": config, "artifacts": str(artifact_root),
        "tracks": results,
        "claims": {"cost_reduction": "not_inferred_by_runner"}}
    output = Path(args.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("a", encoding="utf-8") as stream:
        stream.write(json.dumps(record, sort_keys=True) + "\n")
    print(json.dumps({"run_id": run_id, "result_file": str(output),
                      "artifacts": str(artifact_root)}, indent=2))


def validate_config(config):
    model = config.get("model", {})
    required = [model.get("provider"), model.get("name"), model.get("version_or_snapshot"),
                config.get("reasoning_budget"), config.get("tool_permissions"),
                config.get("task_spec_hash"), config.get("acceptance_oracle_hash"),
                config.get("starting_fixture_pair_id"),
                config.get("documentation_access"), config.get("trial_count_planned")]
    environment = config.get("execution_environment", {})
    required.extend([environment.get("os"), environment.get("release")])
    if any(value is None or value == "" for value in required):
        raise SystemExit("experiment config is incomplete; fill model/version, reasoning budget, permissions, environment, task/oracle hashes, paired starter id, docs access, and planned trial count")
    if not isinstance(config["trial_count_planned"], int) or config["trial_count_planned"] < 2:
        raise SystemExit("trial_count_planned must be at least 2")


def numeric(track, metric):
    value = track.get("telemetry", {}).get(metric)
    if metric == "total_tokens":
        in_tokens = track.get("telemetry", {}).get("input_tokens")
        out_tokens = track.get("telemetry", {}).get("output_tokens")
        if isinstance(in_tokens, (int, float)) and isinstance(out_tokens, (int, float)):
            return in_tokens + out_tokens
    if metric == "task_completion_seconds" and value is None:
        value = track.get("agent", {}).get("duration_seconds")
    return value if isinstance(value, (int, float)) and not isinstance(value, bool) else None


def summarize(records):
    metrics = ["input_tokens", "output_tokens", "total_tokens", "reasoning_tokens", "model_calls",
               "tool_calls", "retry_attempts", "api_cost", "task_completion_seconds",
               "runtime_latency_ms", "peak_memory_kb", "handwritten_lines", "generated_lines"]
    out = {"runs": len(records), "paired_functional_passes": 0,
           "acceptance_passes": 0, "acceptance_executions": 0,
           "metrics": {m: {"available_pairs": 0, "mean_conventional": None,
                           "mean_horug": None, "mean_relative_reduction_percent": None,
                           "paired_values": []} for m in metrics}}
    for rec in records:
        a, b = rec.get("tracks", {}).get("conventional", {}), rec.get("tracks", {}).get("horug", {})
        passed = a.get("acceptance", {}).get("status") == "passed" and b.get("acceptance", {}).get("status") == "passed"
        out["paired_functional_passes"] += int(passed)
        for track in (a, b):
            if track.get("acceptance", {}).get("status") in {"passed", "failed", "timeout", "launch_error"}:
                out["acceptance_executions"] += 1
                out["acceptance_passes"] += track["acceptance"]["status"] == "passed"
        for metric in metrics:
            av, bv = numeric(a, metric), numeric(b, metric)
            if av is None or bv is None:
                continue
            row = out["metrics"][metric]
            row["paired_values"].append({"conventional": av, "horug": bv,
                                        "relative_reduction_percent": ((av - bv) / av * 100) if av else None,
                                        "both_tracks_passed": passed})
    for metric, row in out["metrics"].items():
        values = [v for v in row["paired_values"] if v["both_tracks_passed"]]
        row["available_pairs"] = len(values)
        if values:
            row["mean_conventional"] = sum(v["conventional"] for v in values) / len(values)
            row["mean_horug"] = sum(v["horug"] for v in values) / len(values)
            reductions = [v["relative_reduction_percent"] for v in values
                          if v["relative_reduction_percent"] is not None]
            if reductions:
                row["mean_relative_reduction_percent"] = sum(reductions) / len(reductions)
            row["net_conventional_minus_horug"] = sum(
                v["conventional"] - v["horug"] for v in values)
            if len(values) >= 2:
                row["uncertainty"] = bootstrap_mean_ci(
                    [v["relative_reduction_percent"] for v in values
                     if v["relative_reduction_percent"] is not None], metric)
            else:
                row["uncertainty"] = "not_estimated_single_paired_trial"
        else:
            row["uncertainty"] = "unavailable_until_paired_successful_trials_with_telemetry"
        row.pop("paired_values")
    out["acceptance_pass_rate"] = (out["acceptance_passes"] / out["acceptance_executions"]
                                    if out["acceptance_executions"] else None)
    return out


def bootstrap_mean_ci(values, metric):
    if len(values) < 2:
        return "not_estimated"
    import random
    rng = random.Random(90125 + sum(map(ord, metric)))
    means = []
    for _ in range(10000):
        means.append(sum(rng.choice(values) for _ in values) / len(values))
    means.sort()
    return {"method": "percentile_bootstrap", "resamples": 10000,
            "confidence_level": 0.95,
            "lower": means[int(0.025 * (len(means) - 1))],
            "upper": means[int(0.975 * (len(means) - 1))]}


def report(args):
    records = []
    with Path(args.input).open(encoding="utf-8") as stream:
        for line_number, line in enumerate(stream, 1):
            if line.strip():
                try:
                    records.append(json.loads(line))
                except json.JSONDecodeError as exc:
                    raise SystemExit(f"invalid JSONL at line {line_number}: {exc}")
    result = {"schema_version": 1, "generated_utc": dt.datetime.now(dt.timezone.utc).isoformat(),
              "summary": summarize(records),
              "by_task": {task_id: summarize([r for r in records if r.get("task_id") == task_id])
                          for task_id in sorted({r.get("task_id", "unknown") for r in records})},
              "evidence_policy":
              "Only recorded, paired telemetry from trials where both acceptance suites pass contributes to cost or token reductions."}
    rendered = json.dumps(result, indent=2, sort_keys=True)
    if args.output:
        Path(args.output).write_text(rendered + "\n", encoding="utf-8")
    print(rendered)


def fingerprint(args):
    catalog = read_json(args.catalog)
    category, operation = resolve_task(catalog, args.task)
    if category is None:
        raise SystemExit(f"unknown task id: {args.task}")
    oracle_path = Path(args.oracle_file)
    print(json.dumps({"task_id": args.task,
                      "task_spec_hash": task_hash(category, operation),
                      "acceptance_oracle_hash": "sha256:" + hashlib.sha256(
                          oracle_path.read_bytes()).hexdigest()}, indent=2))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    run = sub.add_parser("execute", help="run one paired task trial")
    run.add_argument("--task", required=True)
    run.add_argument("--workspace-conventional", required=True)
    run.add_argument("--workspace-horug", required=True)
    run.add_argument("--agent-conventional", required=True, help="argv JSON array or command string")
    run.add_argument("--agent-horug", required=True, help="argv JSON array or command string")
    run.add_argument("--test-conventional", required=True, help="argv JSON array or command string")
    run.add_argument("--test-horug", required=True, help="argv JSON array or command string")
    run.add_argument("--config", required=True)
    run.add_argument("--oracle-file", required=True,
                     help="frozen independent oracle file whose hash matches config")
    run.add_argument("--telemetry", help="JSON keyed by conventional and horug")
    run.add_argument("--catalog", default=str(CATALOG))
    run.add_argument("--artifacts", default="raw/artifacts")
    run.add_argument("--output", default="raw/results.jsonl")
    run.add_argument("--trial", type=int, required=True)
    run.add_argument("--order", choices=["conventional-first", "horug-first", "random"], default="random")
    run.add_argument("--random-seed", type=int, default=0)
    run.add_argument("--timeout", type=int, default=3600)
    rep = sub.add_parser("report", help="summarize raw JSONL results")
    rep.add_argument("--input", default="raw/results.jsonl")
    rep.add_argument("--output")
    fp = sub.add_parser("fingerprint", help="calculate task and oracle hashes for config")
    fp.add_argument("--task", required=True)
    fp.add_argument("--oracle-file", required=True)
    fp.add_argument("--catalog", default=str(CATALOG))
    args = parser.parse_args()
    if args.action == "execute":
        execute(args)
    elif args.action == "report":
        report(args)
    else:
        fingerprint(args)


if __name__ == "__main__":
    main()
