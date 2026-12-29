import hashlib
import subprocess
import sys

actual = subprocess.check_output([sys.argv[1]], timeout=10)
if hashlib.sha256(actual).hexdigest() != "6953073b3647312fd0c01a0a31d48daffb679a04893306ed3533bee25871295a":
    raise SystemExit("Drawing operations differ from the reviewed 240x320 reference")

alternate = subprocess.check_output([sys.argv[1], "alternate"], timeout=10)
if b"Display: 800 x 480 LCD" not in alternate or b"240 x 320" in alternate:
    raise SystemExit("Statistics did not reflect supplied capabilities")
