"""Verify pre-extraction byte fixtures from portable codec/service executables."""
import json
from pathlib import Path
import subprocess
import sys


def main():
    binary, reference = map(Path, sys.argv[1:3])
    field = sys.argv[3]
    result = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
    if result.returncode or result.stderr:
        raise RuntimeError(f"Record assertions failed: {result.returncode}\n{result.stderr}")
    rows = [line.split() for line in result.stdout.splitlines()]
    expected = json.loads(reference.read_text())[field]
    if any(len(row) != 2 for row in rows) or len(rows) != len(expected) or dict(rows) != expected:
        raise RuntimeError("Record byte fixtures differ from accepted 003-08")
    print(f"PASS {len(expected)} portable record fixtures with exact accepted bytes")


if __name__ == "__main__":
    main()
