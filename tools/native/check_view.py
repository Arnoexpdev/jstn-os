import hashlib
import subprocess
import sys

actual = subprocess.check_output([sys.argv[1]], timeout=10)
if hashlib.sha256(actual).hexdigest() != "5a68d918521a1d50b002b70bf30231eb652b68ba4e9e73e6e07a7f23e1af68ae":
    raise SystemExit("Drawing operations differ from the reviewed 240x320 reference")

alternate = subprocess.check_output([sys.argv[1], "alternate"], timeout=10)
if b"Display: 800 x 480 LCD" not in alternate or b"240 x 320" in alternate:
    raise SystemExit("Statistics did not reflect supplied capabilities")
