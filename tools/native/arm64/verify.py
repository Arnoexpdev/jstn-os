"""Compare the cross-build to the amd64 target graph and inspect ELF without execution."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import subprocess


def require(test, reason):
    if not test:
        raise SystemExit(reason)


def sources(path, cross):
    result = Counter()
    for entry in json.loads(path.read_text()):
        cmd = entry["command"]
        if cross:
            require("aarch64-linux-gnu-" in cmd and "--sysroot=/opt/arm64" in cmd, cmd)
            require("x86_64-linux-gnu" not in cmd and " -I/usr/" not in cmd, cmd)
        source = entry["file"]
        if source.startswith("/src/"):
            target = re.search(r"CMakeFiles/([^/]+)\.dir/", cmd)
            require(target, cmd)
            result[target[1], source] += 1
    return result


def readelf(path):
    output = subprocess.check_output(
        [args.readelf, "-W", "-h", "-l", "-d", path], text=True)
    for pattern in (r"Class:\s+ELF64", r"Machine:\s+AArch64", r"Data:.*little endian"):
        require(re.search(pattern, output), f"Invalid ABI {path}")
    return output


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("build", type=Path)
parser.add_argument("reference", type=Path)
parser.add_argument("--readelf", default="aarch64-linux-gnu-readelf")
parser.add_argument("--sysroot", type=Path, default=Path("/opt/arm64"))
args = parser.parse_args()
build, reference = args.build, args.reference
native = sources(reference, False)
arm = sources(build / "compile_commands.json", True)
require(arm and native == arm, f"Target/source mismatch {native-arm} {arm-native}")
print("Matching repository translation units", sum(arm.values()))
root = args.sysroot.resolve()
lib = root / "usr/lib/aarch64-linux-gnu"
loader = "/lib/ld-linux-aarch64.so.1"
pending = [lib / Path(loader).name]
seen = set()
for path in (build / "tools/native/desktop/atlas_desktop", build / "atlas_headless",
             build / "atlas_codec_check"):
    elf = readelf(path)
    require(f"Requesting program interpreter: {loader}]" in elf, f"Wrong loader {path}")
    require("(RPATH)" not in elf and "(RUNPATH)" not in elf, f"Unexpected search path {path}")
    print(hashlib.sha256(path.read_bytes()).hexdigest(), path)
    pending.append(path)

while pending:
    path = pending.pop()
    if path in seen:
        continue
    seen.add(path)
    elf = readelf(path)
    search = []
    for paths in re.findall(r"\((?:RUNPATH|RPATH)\).*?\[(.*?)\]", elf):
        for folder in paths.split(":"):
            require(folder.startswith("/"), f"Unexpected library search path {folder}")
            search.append(root / folder.lstrip("/"))
    for name in re.findall(r"\(NEEDED\).*?\[(.*?)\]", elf):
        dep = next((base/name for base in search + [lib] if (base/name).is_file()), None)
        require(dep and root in dep.resolve().parents, f"{path} needs {name} outside sysroot")
        pending.append(dep)
print("Verified ARM64 ELF closure", len(seen))
