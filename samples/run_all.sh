#!/usr/bin/env bash
set -euo pipefail

sample_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
projects=(
  session-1-symbolic-diagnostics
  session-2-natural-language
  session-3-control-system
  session-4-npc-behaviour
  session-5-intent-recognition
  session-6-information-extraction
)

for project in "${projects[@]}"; do
  printf '\n== %s ==\n' "$project"
  cmake -S "$sample_root/$project" -B "$sample_root/$project/build"
  cmake --build "$sample_root/$project/build" --parallel
  ctest --test-dir "$sample_root/$project/build" --output-on-failure
done

printf '\n== Repeated execution ==\n'
python3 -B "$sample_root/check_reproducibility.py"

printf '\n== Session 7 harness ==\n'
python3 -B -m unittest discover -s "$sample_root/session-7-development-cost/tests" -v
python3 "$sample_root/session-7-development-cost/runner.py" \
  fingerprint --task control.initial \
  --oracle-file "$sample_root/session-7-development-cost/oracles/control.initial.json"
python3 "$sample_root/session-7-development-cost/runner.py" report --input /dev/null >/dev/null
