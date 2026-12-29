"""Compare real legacy codecs with byte fixtures captured before 003-07."""
import json
from pathlib import Path
import subprocess
import sys


def main():
    binary, reference = map(Path, sys.argv[1:])
    result = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
    if result.returncode or result.stderr:
        raise RuntimeError(f"Blob contract assertions failed: {result.returncode}\n{result.stderr}")
    lines = [line.split() for line in result.stdout.splitlines()]
    expected = json.loads(reference.read_text())["blobs"]
    if any(len(parts) != 2 for parts in lines) or len(lines) != len(expected):
        raise RuntimeError("Unexpected encoded fixture inventory")
    actual = dict(lines)
    if actual != expected:
        raise RuntimeError("Legacy keys or encoded bytes differ from accepted 003-06 fixtures")
    print("PASS blob port: missing/error/rollback/capacity assertions; "
          "Contacts 60 B, preferences 2 B, SMS 362 B exact")


if __name__ == "__main__":
    main()
