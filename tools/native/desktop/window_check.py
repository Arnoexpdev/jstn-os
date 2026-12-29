import gzip
from pathlib import Path
from PIL import Image
import subprocess
import sys

subprocess.run([sys.argv[1]], check=True, timeout=20)
reference = Path(__file__).parents[1] / "raster" / "reference.raw.gz"
expected = gzip.decompress(reference.read_bytes())[:9600]
with Image.open("home.bmp") as home:
    if home.size != (240, 320) or home.convert("1").tobytes() != bytes(b ^ 255 for b in expected):
        raise SystemExit("SDL2 Home pixels differ from GFX reference")
