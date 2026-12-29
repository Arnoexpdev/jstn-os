"""Exercise the product in an unprivileged ARM64 tool container, without a seat."""
import configparser
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import time

here = Path(__file__).resolve().parent
units = sorted(here.glob("*.service"))
subprocess.run(["systemd-analyze", "verify", "--man=no", *units], check=True)
subprocess.run(["systemd-sysusers", "--dry-run", here / "atlas.conf"], check=True)
unit = configparser.ConfigParser(interpolation=None, strict=False)
service = here / "atlas.service"
unit.read(service)
assert unit["Unit"]["StartLimitBurst"] == "5"
assert unit["Unit"]["StartLimitIntervalSec"] == "90"
assert unit["Service"]["Restart"] == "always" and unit["Service"]["RestartSec"] == "5"
assert unit["Service"]["StateDirectoryMode"] == "0700"
env = os.environ.copy()
for line in service.read_text().splitlines():
    if line.startswith("Environment="):
        _, key, value = line.split("=", 2)
        env[key] = value
exe, *dirs = shlex.split(unit["Service"]["ExecStart"])
assert dirs == ["/var/lib/" + item for item in unit["Service"]["StateDirectory"].split()]
assert env["SDL_VIDEODRIVER"] == "KMSDRM"
with tempfile.TemporaryDirectory() as tmp:
    paths = [Path(tmp) / Path(x).name for x in dirs]
    for path in paths:
        path.mkdir(mode=0o700)
    command = [exe, *paths]
    def fail(marker):
        result = subprocess.run(command, capture_output=True, env=env, timeout=5)
        assert result.returncode == 1 and marker in result.stderr, result
    fail(b"KMSDRM")
    env.update(SDL_VIDEODRIVER="dummy", ATLAS_PREVIEW_TRACE="1")
    paths[0].chmod(0o755)
    fail(b"Private storage unavailable")
    paths[0].chmod(0o700)
    for attempt in range(2):
        child = subprocess.Popen(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        try:
            time.sleep(1)
            assert child.poll() is None
            fail(b"Private storage unavailable")
            child.terminate()
            out, err = child.communicate(timeout=5)
            assert b"Home selection=0" in out and b"complete=1 voice=0" in out, (out, err)
        finally:
            if child.poll() is None:
                child.kill()
                child.wait()
print("PASS units, users, retry limits, missing DRM, private storage, contention and two dummy starts")
