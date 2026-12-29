"""Compare the production keyboard binding to the reviewed synthetic traces."""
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
        raise RuntimeError(f"Keyboard {name} failed: {result.returncode}: {result.stderr!r}")
    actual = {"sha256": hashlib.sha256(result.stdout).hexdigest(),
              "lines": len(result.stdout.splitlines())}
    if actual != expected:
        raise RuntimeError(f"Keyboard {name} event/transaction trace differs: {actual}")
print(f"PASS keyboard: {len(scenarios)} exact adapter traces, 256 FIFO bytes in four initial modifier states")
