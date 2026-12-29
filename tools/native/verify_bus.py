"""Compare exact current bus traces against pre-003-13 source fixtures."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

binary, reference, scenario = sys.argv[1:]
result = subprocess.run([binary], capture_output=True, timeout=15)
if result.returncode or result.stderr:
    raise RuntimeError(f"Bus {scenario} failed: {result.returncode}: {result.stderr!r}")
expected = json.loads(Path(reference).read_text())["scenarios"][scenario]
actual = {"sha256": hashlib.sha256(result.stdout).hexdigest(), "lines": len(result.stdout.splitlines())}
if actual != expected:
    raise RuntimeError(f"Bus {scenario} startup/transaction trace differs: {actual}")
print(f"PASS bus {scenario}: exact pre-extraction trace")
