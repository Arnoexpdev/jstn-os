"""Compare real touch wrapper transactions/results against pre-extraction traces."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

binary, reference = sys.argv[1:]
scenarios = json.loads(Path(reference).read_text())["scenarios"]
for name, expected in scenarios.items():
    result = subprocess.run([binary, name], capture_output=True, timeout=15)
    if result.returncode or result.stderr:
        raise RuntimeError(f"Touch {name} failed: {result.returncode}: {result.stderr!r}")
    actual = {"sha256": hashlib.sha256(result.stdout).hexdigest(),
              "lines": len(result.stdout.splitlines())}
    if actual != expected:
        raise RuntimeError(f"Touch {name} transaction/result trace differs: {actual}")
print(f"PASS touch: {len(scenarios)} exact pre-extraction transaction/result traces")
