"""Compare extracted SDK mount and actual boot binding with accepted traces."""
import json
from pathlib import Path
import subprocess
import sys


def main():
    binary, reference = map(Path, sys.argv[1:3])
    mode = sys.argv[3] if len(sys.argv) == 4 else "boot"
    if mode not in {"boot", "mount"}:
        raise RuntimeError("Unknown mount verification mode")
    command = [str(binary)] + (["--mount-only"] if mode == "mount" else [])
    result = subprocess.run(command, capture_output=True, text=True, timeout=30)
    if result.returncode or result.stderr:
        raise RuntimeError(f"Mount assertions failed: {result.returncode}\n{result.stderr}")
    actual = [json.loads(line) for line in result.stdout.splitlines()]
    expected = json.loads(reference.read_text())["cases"]
    if mode == "mount":
        expected = [dict(row) for row in expected if row["case"] not in {
            "committed_restart", "committed_missing_store", "migration_read_error"}]
        for row in expected:
            row["marker"] = ""
            row["events"] = [event for event in row["events"]
                             if not event.startswith("serial:sms storage ready")]
    if actual != expected:
        raise RuntimeError(f"{mode} calls/logs/results/markers differ from accepted 003-07")
    print(f"PASS {mode}: {len(actual)} exact pre-extraction SDK/boot traces, no device operations")


if __name__ == "__main__":
    main()
