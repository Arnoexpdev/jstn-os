"""Build a fresh regular file only. Never mount partitions or open a device."""
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess

from bundle import HERE, SYSTEM, collect, digest

BASE = "6daea5bdc6b1a65fd3d828d246517087334e72d4448e80f2f97327de4b0098d1"
BOOT = 16384 * 512
ROOT = 1064960 * 512
SIZE = ROOT + 4292608 * 512
UNITS = "/etc/systemd/system"
SERVICES = ("atlas.service", "atlas-console.service")
MASKS = ("getty@tty1.service", "getty@tty2.service", "userconfig.service",
         "ssh.service", "ssh.socket", "sshswitch.service", "rpi-eeprom-update.service")
LINKS = {UNITS + "/" + unit: "/dev/null" for unit in MASKS}
LINKS.update({UNITS + "/multi-user.target.wants/" + name: "../" + name for name in SERVICES})
LINKS[UNITS + "/ctrl-alt-del.target"] = "/usr/lib/systemd/system/poweroff.target"
LINKS[UNITS + "/default.target"] = "/usr/lib/systemd/system/multi-user.target"
LINKS["/usr/lib/aarch64-linux-gnu/dri"] = "/opt/atlas/lib/dri"
OVERLAY = {UNITS + "/" + unit: unit for unit in SERVICES}
OVERLAY["/opt/atlas/console.sh"] = "console.sh"
OVERLAY["/usr/lib/sysusers.d/atlas.conf"] = "atlas.conf"
OVERLAY["/etc/systemd/journald.conf.d/atlas.conf"] = "atlas-journal.conf"


def require(test, message):
    if not test:
        raise RuntimeError(message)


def run(*args):
    return subprocess.check_output(args, text=True)


def fs(command):
    return run("debugfs", "-R", command, "root.img")


def make():
    lock = json.loads((HERE / "inputs.json").read_text())
    require(Path("/builder-packages").read_bytes() == (HERE / "builder-packages.lock").read_bytes(),
            "builder package drift")
    for name, wanted in lock["product"].items():
        require(digest(HERE / name) == wanted, "input drift: " + name)
    runtime = collect(Path("/input/atlas_desktop"), Path("runtime"))
    require(runtime == json.loads((HERE / "runtime.lock.json").read_text()), "runtime drift")
    files = {"/opt/atlas/" + name: Path("runtime") / name for name in runtime}
    files.update({dst: HERE / src for dst, src in OVERLAY.items()})
    commands = ["set_current_time @1797897600"]
    for directory in ("/opt/atlas", "/opt/atlas/lib", "/opt/atlas/lib/dri",
                      "/etc/systemd/journald.conf.d"):
        commands.append("mkdir " + directory)
    for dest, src in sorted(files.items()):
        mode = "0100755" if dest == "/opt/atlas/atlas_desktop" else "0100644"
        commands.extend([f"write {src} {dest}", f"set_inode_field {dest} mode {mode}"])
        for field in ("atime", "mtime", "ctime", "crtime"):
            commands.append(f"set_inode_field {dest} {field} @1797897600")
            commands.append(f"set_inode_field {dest} {field}_extra 0")
    commands.extend(f"symlink {dst} {target}" for dst, target in sorted(LINKS.items()))
    Path("overlay.commands").write_text("\n".join(commands) + "\n")
    subprocess.run(["debugfs", "-w", "-f", "overlay.commands", "root.img"],
                   stdout=subprocess.DEVNULL, check=True)
    return files


def inspect(files):
    report = run("e2fsck", "-fn", "root.img")
    require("Fix?" not in report and "WARNING" not in report, report)
    print(report)
    for dest, target in LINKS.items():
        require(f'Fast link dest: "{target}"' in fs("stat " + dest), dest)
    Path("verify").mkdir()
    names = {}
    for index, (dest, source) in enumerate(sorted(files.items())):
        target = Path("verify") / str(index)
        names[dest] = digest(source)
        subprocess.run(["debugfs", "-R", f"dump {dest} {target}", "root.img"], check=True)
        require(digest(target) == names[dest], dest)
    require("0755" in fs("stat /opt/atlas/atlas_desktop"), "executable mode")
    for name in sorted(SYSTEM | {"ld-linux-aarch64.so.1", "libudev.so.1.7.5"}):
        require("Inode:" in fs("stat /usr/lib/aarch64-linux-gnu/" + name), name)
    accounts = {line.split(":")[0]: line.split(":")[1][:1] for line in
                fs("cat /etc/shadow").splitlines()}
    require(all(accounts.get(n) in ("!", "*") for n in ("root", "pi")), "account state")
    require("PARTUUID=f4de5f2f-02" in fs("cat /etc/fstab"), "wrong root")
    require("systemd-sysusers.service" in fs("ls -p /usr/lib/systemd/system/sysinit.target.wants"),
            "missing sysusers")
    return names


def build():
    require(os.geteuid() != 0, "use a non-root container user")
    base = Path("/input/base.img")
    require(stat.S_ISREG(base.lstat().st_mode) and base.stat().st_size == SIZE and
            digest(base) == BASE, "unexpected base")
    Path("build").mkdir(mode=0o700)
    os.chdir("build")
    os.environ["E2FSPROGS_FAKE_TIME"] = "1797897600"
    with base.open("rb") as stream, open("root.img", "xb") as root:
        stream.seek(ROOT)
        shutil.copyfileobj(stream, root, 1048576)
    files = make()
    names = inspect(files)
    image = Path("jstn-os.img")
    with image.open("xb") as out, base.open("rb") as stream, open("root.img", "rb") as root:
        for _ in range(ROOT // 1048576):
            out.write(stream.read(1048576))
        shutil.copyfileobj(root, out, 1048576)
    require(image.stat().st_size == SIZE, "size")
    table = json.loads(run("sfdisk", "--json", image))["partitiontable"]
    require([(p["start"], p["size"], p["type"]) for p in table["partitions"]] ==
            [(16384, 1048576, "c"), (1064960, 4292608, "83")], "partition layout")
    fat = str(image) + "@@" + str(BOOT)
    boot = {}
    for name in ["config.txt", "cmdline.txt", "kernel8.img", "bcm2710-rpi-3-b-plus.dtb",
                 "start.elf", "fixup.dat", "overlays/vc4-kms-v3d.dtbo"]:
        path = Path(name).name
        subprocess.run(["mcopy", "-i", fat, "::" + name, path], check=True)
        boot[name] = digest(Path(path))
    config = Path("config.txt").read_text().splitlines()
    require("dtoverlay=vc4-kms-v3d" in config and "arm_64bit=1" in config, "KMS config")
    require("root=PARTUUID=f4de5f2f-02" in Path("cmdline.txt").read_text(), "cmdline")
    with image.open("rb") as stream:
        import hashlib
        stream.seek(BOOT)
        part = hashlib.sha256()
        for _ in range((ROOT - BOOT) // 1048576):
            part.update(stream.read(1048576))
        root_hash = hashlib.sha256()
        for block in iter(lambda: stream.read(1048576), b""):
            root_hash.update(block)
    require(root_hash.hexdigest() == digest(Path("root.img")), "root copy")
    manifest = dict(base=BASE, image=digest(image), bytes=SIZE, table=table,
                    boot=boot, fat=part.hexdigest(), root=root_hash.hexdigest(),
                    overlay=names, links=LINKS)
    Path("manifest.json").write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
    print("PASS", manifest["image"], SIZE)


if __name__ == "__main__":
    build()
