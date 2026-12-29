"""Use real X11 events and capture the visible SDL client in a private Xvfb session."""
from pathlib import Path
from PIL import ImageGrab
import gzip
import os
import subprocess
import sys
import tempfile
import time


def x(*args):
    return subprocess.check_output(["xdotool", *map(str, args)], text=True, timeout=8).strip()


def wait_for(predicate, description):
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        if predicate():
            return
        if app.poll() is not None:
            break
        time.sleep(0.05)
    raise RuntimeError(description + "\n" + log.read_text())


def page(name, selection, contacts=None):
    prefix = f"{name} selection={selection} "
    if contacts is not None:
        prefix += f"contacts={contacts} "
    wait_for(lambda: (log.read_text().splitlines() or [""])[-1].startswith(prefix), prefix)


def shot(name, size):
    geometry = dict(item.split("=") for item in x("getwindowgeometry", "--shell", win).splitlines())
    left, top, w, h = (int(geometry[key]) for key in ("X", "Y", "WIDTH", "HEIGHT"))
    assert (w, h) == size
    image = ImageGrab.grab((left, top, left+w, top+h), xdisplay=os.environ["DISPLAY"])
    image.save(name + ".png")
    return image


def keys(*sequence):
    x("key", "--delay", 75, *sequence)


reference = Path(__file__).parents[1] / "raster" / "reference.raw.gz"
expected = bytes(b ^ 255 for b in gzip.decompress(reference.read_bytes())[:9600])
with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    paths = [root / name for name in ("blobs", "records")]
    for path in paths:
        path.mkdir(mode=0o700)
    for attempt, logical in enumerate([[], ["480", "640"]]):
        log = Path(f"desktop-{attempt}.log")
        with log.open("w") as out:
            app = subprocess.Popen([sys.argv[1], *paths, *logical], stdout=out,
                                   env=dict(os.environ, ATLAS_PREVIEW_TRACE="1"))
        try:
            win = x("search", "--sync", "--onlyvisible", "--name", "^Atlas OS$").splitlines()[0]
            x("windowfocus", win)
            page("Home", 0)
            time.sleep(0.25)
            home = shot(f"home-{attempt}", (480,640))
            # Live status text reflects the runtime clock and hardware availability.
            actual = home.convert("1").resize((240,320), 0).tobytes()
            assert actual[32*30:] == expected[32*30:]
            if not attempt:
                keys("q")
                page("Notification shade", 0)
                shot("shade", (480,640))
                keys("Up", "Return")
                page("Power", 0)
                keys("BackSpace")
                page("Notification shade", 0)
                keys("BackSpace")
                page("Home", 0)
                for index, name in enumerate(("Messages", "Contacts", "Settings", "Phone", "Notes", "Maps", "Extras")):
                    if index:
                        keys("Down")
                    keys("Return")
                    page(name, index)
                    shot(f"route-{index}", (480,640))
                    if name == "Settings":
                        for pos, child in enumerate(("Cellular", "Wi-Fi & Bluetooth", "Battery",
                                                     "Date & Time", "System Statistics", "Hardware Diagnostics")):
                            if pos:
                                keys("Down")
                            keys("Return")
                            page(child, index)
                            keys("BackSpace")
                            page("Settings", index)
                    if name == "Extras":
                        keys("Return")
                        page("Dice", index)
                        initial = shot("dice-ready", (480,640))
                        previous = log.read_text().splitlines()[-1]
                        keys("Return")
                        wait_for(lambda: log.read_text().splitlines()[-1] != previous, "first roll")
                        rolled = shot("dice-rolled", (480,640))
                        die = (94, 142, 388, 436)
                        assert initial.crop(die).tobytes() != rolled.crop(die).tobytes()
                        keys("BackSpace")
                        page("Extras", index)
                    if name == "Notes":
                        note = paths[0] / "note_v1_0.blob"
                        keys("n", "t", "Return", "a", "shift+Return", "b", "Return", "Return")
                        wait_for(lambda: note.exists() and note.read_bytes()[31:35] == b"a\nb\0",
                                 "saved multiline note")
                        keys("e", "x", "Return", "Left", "y", "Return", "Return")
                        wait_for(lambda: note.read_bytes().startswith(b"tx\0") and
                                 note.read_bytes()[31:36] == b"a\nyb\0", "edited note")
                        keys("d", "Escape", "d", "Return")
                        wait_for(lambda: note.read_bytes() == b"\0", "confirmed deletion")
                    keys("BackSpace")
                    page("Home", index)
                keys(*(["Up"] * 5), "Return")
                page("Contacts", 1, 0)
                keys("n", "Return", "a", "Return", "Return", *"1234567890", "Return", "Return")
                page("Contact", 1, 1)
                keys("m")
                page("New SMS", 1, 1)
                direct = shot("contact-sms", (480,640))
                keys("x", "Escape", "Down", "Return")
                page("Contact", 1, 1)
                keys("BackSpace", "BackSpace", "Up", "Return", "n", *"1234567890", "Return")
                page("New SMS", 0, 1)
                manual = shot("manual-sms", (480,640))
                # Entering a saved number and coming from Contacts must draw
                # exactly the same recipient label and editor.
                body = (0, 144, 480, 640)
                assert direct.crop(body).tobytes() == manual.crop(body).tobytes()
                keys("Escape")
                page("Messages", 0, 1)
            else:
                x("windowsize", "--sync", win, 800, 480)
                time.sleep(0.4)
                wide = shot("wide", (800,480))
                assert wide.getpixel((10,120)) == (64,64,64)
                x("mousemove", "--window", win, 10, 120, "click", 1)
                time.sleep(0.15)
                page("Home", 0)
                x("mousemove", "--window", win, 265, 127, "mousedown", 1)
                # A focus change cancels the pending Home tap. A fresh click launches.
                info = subprocess.check_output(["xwininfo", "-root", "-int"], text=True)
                root_id = info.split("Window id: ")[1].split()[0]
                x("windowfocus", root_id, "mouseup", 1)
                time.sleep(0.15)
                page("Home", 0)
                x("windowfocus", win, "mousemove", "--window", win, 265, 127, "click", 1)
                page("Messages", 0)
                x("mousemove", "--window", win, 250, 72, "click", 1)
                page("Home", 0)
                keys("s", "Return")
                page("Contacts", 1, 1)
            keys("F12")
            assert app.wait(timeout=5) == 0
            frames = [row for row in log.read_text().splitlines() if " frame=" in row]
            assert frames and all("complete=1 voice=0 wifi=Unavailable bluetooth=Unavailable battery=-1"
                                  in row for row in frames), frames[:2]
        finally:
            if app.poll() is None:
                app.kill()
                app.wait()
