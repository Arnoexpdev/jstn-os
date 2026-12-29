"""Verify byte-identical fixture traces and meaningful CLI failure statuses."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def run(binary, *arguments):
    return subprocess.run([str(binary), *map(str, arguments)], capture_output=True,
                          timeout=30)


def main():
    binary, directory = map(Path, sys.argv[1:])
    scenarios = sorted(directory.glob("*.atlas"))
    assert len(scenarios) == 6, "Unexpected scenario inventory"
    assertions = 0
    for scenario in scenarios:
        attempts = [run(binary, scenario) for _ in range(3)]
        for result in attempts:
            assert result.returncode == 0, result.stderr.decode()
            assert not result.stderr, result.stderr.decode()
        assert len({result.stdout for result in attempts}) == 1, scenario.name
        trace = [json.loads(line) for line in attempts[0].stdout.splitlines()]
        assert trace[0]["scope"] == "shell-service-fixture"
        assert trace[0]["devices"] == "none"
        assert trace[-1]["result"] == "pass" and trace[-1]["assertions"] > 0
        assertions += trace[-1]["assertions"]
    assert run(binary).returncode == 2
    with tempfile.TemporaryDirectory(prefix="atlas-harness-") as temporary:
        path = Path(temporary) / "invalid.atlas"
        assert run(binary, path).returncode == 1
        invalid = [
            ("boot unavailable\nexpect page Wrong\n", b"expected"),
            ("boot unavailable\nexpect unknown 0\n", b"unknown observation"),
            ("boot unavailable\nbogus\n", b"unknown command"),
            ("boot unavailable\nkey 256 a 1\n", b"out of range"),
            ("boot unavailable\nadvance -1\n", b"unsigned integer"),
            ("boot unavailable\npress ENTER extra\n", b"unexpected argument"),
            ("boot unavailable\n", b"no assertions"),
            ("press ENTER\n", b"boot must be the first"),
        ]
        for script, message in invalid:
            path.write_text(script)
            result = run(binary, path)
            assert result.returncode == 1 and message in result.stderr, result.stderr
    print(f"PASS: {len(scenarios)} scenarios x 3 identical traces, "
          f"{assertions} assertions per pass; CLI/negative cases reject correctly")


if __name__ == "__main__":
    main()
