"""Collect only the ARM64 application's private runtime and DRM plugins."""
import ctypes
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
LIB = Path("/usr/lib/aarch64-linux-gnu")
# Retain the target's loader, libc family and device manager.
SYSTEM = {"libc.so.6", "libm.so.6", "libdl.so.2", "libpthread.so.0",
          "librt.so.1", "libresolv.so.2", "libudev.so.1"}


def digest(path):
    with path.open("rb") as stream:
        h = hashlib.sha256()
        for block in iter(lambda: stream.read(1048576), b""):
            h.update(block)
        return h.hexdigest()


def collect(exe, dest):
    dest.mkdir()
    sources = {"atlas_desktop": exe,
               "50_mesa.json": Path("/usr/share/glvnd/egl_vendor.d/50_mesa.json")}
    for name in ["libgbm.so.1", "libEGL.so.1", "libEGL_mesa.so.0", "libGLESv2.so.2",
                 "libGL.so.1", "libdrm.so.2", "dri/vc4_dri.so"]:
        sources["lib/" + name] = LIB / name
    for path in list(sources.values()):
        if path.suffix == ".json":
            continue
        output = subprocess.check_output(["ldd", path], text=True)
        if "not found" in output:
            raise RuntimeError(output)
        for name, source in re.findall(r"(\S+) => (/\S+)", output):
            if name not in SYSTEM:
                sources["lib/" + name] = Path(source)
    manifest = {}
    for name, source in sorted(sources.items()):
        if not name.endswith(".json"):
            with source.open("rb") as f:
                header = f.read(20)
            if header[:6] != b"\x7fELF\x02\x01" or header[18:] != b"\xb7\0":
                raise ValueError(f"Expected AArch64 ELF: {name}")
        out = dest / name
        out.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, out)
        manifest[name] = digest(out)
    (dest / "atlas_desktop").chmod(0o755)
    sdl = ctypes.CDLL(str(dest / "lib/libSDL2-2.0.so.0"))
    sdl.SDL_GetVideoDriver.restype = ctypes.c_char_p
    if b"KMSDRM" not in [sdl.SDL_GetVideoDriver(i) for i in range(sdl.SDL_GetNumVideoDrivers())]:
        raise RuntimeError("No SDL KMSDRM support")
    return manifest


if __name__ == "__main__":
    actual = collect(Path(sys.argv[1]), Path(sys.argv[2]))
    if actual != json.loads((HERE / "runtime.lock.json").read_text()):
        raise SystemExit("Unexpected ARM64 binary or dependency")
    print(f"Verified {len(actual)} runtime files including SDL KMSDRM")
