#!/usr/bin/env python3
"""Run representative sample commands repeatedly and compare exact output."""

import hashlib
import subprocess
from pathlib import Path


ROOT = Path(__file__).resolve().parent
COMMANDS = {
    "symbolic": ["session-1-symbolic-diagnostics/build/symbolic_diagnostics",
                 "--case", "configuration-failure", "--check-determinism"],
    "nlp": ["session-2-natural-language/build/nlp_reference",
            "--text", "Is the device connected?"],
    "control": ["session-3-control-system/build/equipment_controller",
                "--determinism-test"],
    "npc": ["session-4-npc-behaviour/build/npc_world", "--determinism-test"],
    "intent": ["session-5-intent-recognition/build/intent_router",
               "--text", "could you start the service"],
    "extraction": ["session-6-information-extraction/build/log_extractor",
                   "--text", "2026-12-31 10:30:00 ERROR service=database code=503 host=192.168.1.10"],
}


def main(repetitions=10):
    failures = []
    for name, relative in COMMANDS.items():
        argv = [str(ROOT / relative[0]), *relative[1:]]
        observations = []
        for _ in range(repetitions):
            result = subprocess.run(argv, cwd=ROOT.parent, capture_output=True, check=False)
            stdout = result.stdout
            if name == "symbolic":
                stdout = b"\n".join(line for line in stdout.splitlines()
                                     if not line.startswith(b"Controller benchmark ("))
            observations.append((result.returncode, stdout, result.stderr))
        fingerprints = {hashlib.sha256(
            str(code).encode() + b"\0" + out + b"\0" + err).hexdigest()
                        for code, out, err in observations}
        stable = len(fingerprints) == 1 and observations[0][0] == 0
        print(f"{name}: {'stable' if stable else 'FAILED'} ({repetitions} runs)")
        if not stable:
            failures.append(name)
    if failures:
        raise SystemExit("non-reproducible or failing sample(s): " + ", ".join(failures))


if __name__ == "__main__":
    main()
