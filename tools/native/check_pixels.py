"""Compare packed monochrome output to the reviewed monochrome corpus."""
import gzip
import hashlib
from pathlib import Path
import subprocess
import sys

reference = Path(__file__).parent / "raster" / "reference.raw.gz"
expected = gzip.decompress(reference.read_bytes())
if hashlib.sha256(expected).hexdigest() != "8fddff6bcb6d98657c28c440a498cebb2d2bc5afe756a4e35b2f2e4d6019fd1c":
    raise SystemExit("Unexpected reference bitmap corpus")
actual = subprocess.check_output([sys.argv[1]], timeout=60)
if len(actual) != len(expected):
    raise SystemExit(f"Expected {len(expected)} bytes, received {len(actual)}")

size = 240 * 320 // 8
for start in range(0, len(expected), size):
    left = expected[start:start + size]
    right = actual[start:start + size]
    mismatch = left != right
    if mismatch or "--export" in sys.argv[2:]:
        folder = Path("pixel-review")
        folder.mkdir(exist_ok=True)
        prefix = folder / f"frame-{start // size:02d}"
        diff = bytes(a ^ b for a, b in zip(left, right))
        for name, data in (("expected", left), ("actual", right), ("diff", diff)):
            Path(f"{prefix}-{name}.pbm").write_bytes(b"P4\n240 320\n" + data)
        if mismatch:
            raise SystemExit(f"Pixel mismatch. Inspect {prefix}-*.pbm")
