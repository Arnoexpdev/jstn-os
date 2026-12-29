"""Check native provider/migration bytes against the accepted pre-split fixture."""
import json
from pathlib import Path
import subprocess
import sys


def main():
    binary, reference = map(Path, sys.argv[1:])
    result = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
    if result.returncode or result.stderr:
        raise RuntimeError(f"Files/migration assertions failed: {result.returncode}\n{result.stderr}")
    rows = [line.split() for line in result.stdout.splitlines()]
    expected = json.loads(reference.read_text())["files"]
    if any(len(row) != 2 for row in rows) or len(rows) != len(expected) or dict(rows) != expected:
        raise RuntimeError("Record or migration marker bytes differ from accepted 003-07")
    print("PASS Files lifecycle, migration/restart/failure: 74/384/20 bytes unchanged")


if __name__ == "__main__":
    main()
