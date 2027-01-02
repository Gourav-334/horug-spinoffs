#!/usr/bin/env python3
"""Run frozen, track-neutral JSON acceptance vectors through an adapter."""

import argparse
import json
import subprocess
import sys
import tempfile
from pathlib import Path


def check_subset(actual, expected, path="$"):
    errors = []
    if isinstance(expected, dict):
        if "$contains" in expected:
            wanted = expected["$contains"]
            if not isinstance(actual, list):
                return [f"{path}: expected array for $contains"]
            for item in wanted:
                if not any(not check_subset(candidate, item, path + "[]") for candidate in actual):
                    errors.append(f"{path}: missing expected array item {json.dumps(item)}")
            return errors
        if not isinstance(actual, dict):
            return [f"{path}: expected object, got {type(actual).__name__}"]
        for key, value in expected.items():
            if key not in actual:
                errors.append(f"{path}.{key}: missing")
            else:
                errors.extend(check_subset(actual[key], value, f"{path}.{key}"))
    elif isinstance(expected, list):
        if actual != expected:
            errors.append(f"{path}: expected {json.dumps(expected)}, got {json.dumps(actual)}")
    elif actual != expected:
        errors.append(f"{path}: expected {json.dumps(expected)}, got {json.dumps(actual)}")
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture", required=True)
    parser.add_argument("--command-json", required=True,
                        help="JSON argv for the track-neutral adapter executable")
    parser.add_argument("--timeout", type=int, default=60)
    args = parser.parse_args()
    fixture = json.loads(Path(args.fixture).read_text(encoding="utf-8"))
    command = json.loads(args.command_json)
    if not isinstance(command, list) or not all(isinstance(arg, str) for arg in command):
        raise SystemExit("--command-json must be a JSON array of strings")
    outcomes = []
    with tempfile.TemporaryDirectory(prefix="horug-costbench-oracle-") as temp:
        case_path = Path(temp) / "case.json"
        for case in fixture["cases"]:
            case_path.write_text(json.dumps(case["input"], ensure_ascii=False), encoding="utf-8")
            try:
                result = subprocess.run(command + ["--case-json", str(case_path)],
                                        text=True, capture_output=True, timeout=args.timeout,
                                        check=False)
            except (OSError, subprocess.TimeoutExpired) as exc:
                outcomes.append({"case_id": case["id"], "passed": False,
                                 "error": str(exc)})
                continue
            try:
                actual = json.loads(result.stdout)
            except json.JSONDecodeError as exc:
                outcomes.append({"case_id": case["id"], "passed": False,
                                 "error": f"invalid JSON output: {exc}",
                                 "return_code": result.returncode,
                                 "stderr": result.stderr})
                continue
            errors = check_subset(actual, case["expected"])
            outcomes.append({"case_id": case["id"],
                             "passed": result.returncode == 0 and not errors,
                             "return_code": result.returncode, "errors": errors,
                             "stderr": result.stderr})
    passed = sum(item["passed"] for item in outcomes)
    print(json.dumps({"task_id": fixture["task_id"], "passed": passed,
                      "total": len(outcomes), "cases": outcomes}, indent=2))
    return 0 if passed == len(outcomes) else 1


if __name__ == "__main__":
    sys.exit(main())
