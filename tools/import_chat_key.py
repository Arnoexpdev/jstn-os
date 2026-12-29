"""Provision a personal T-Deck over trusted USB. Never accept a key on argv."""
import argparse
import errno
import getpass
import re
import sys
import time
import warnings

import serial
from serial.tools import list_ports


PROTOCOLS = {"openai": b"ATLAS-KEY1", "gemini": b"ATLAS-GEM1"}


def detect_phone():
    phones = [p.device for p in list_ports.comports()
              if (p.vid, p.pid) == (0x303A, 0x1001)
              and p.product in ("Jstn OS Gadget", "AtlasOS Gadget")]
    if not phones:
        raise RuntimeError("No Jstn OS phone detected. Boot the phone and connect a USB data cable.")
    if len(phones) > 1:
        raise RuntimeError("Multiple Jstn OS phones detected. Connect only the intended phone or specify its port.")
    return phones[0]


def open_phone(device):
    try:
        return serial.Serial(device, 115200, timeout=0.4, write_timeout=3)
    except OSError as error:
        if error.errno == errno.ENOENT:
            raise RuntimeError("USB port does not exist. Omit the port to detect the phone automatically.") from None
        raise RuntimeError("Cannot open USB port. Close any serial monitor and check port permissions.") from None


def await_status(port, protocol, expected, seconds):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        line = port.read_until(b"\n", 192).strip()
        if line == protocol + b" " + expected:
            return
        if line == protocol + b" ERROR":
            raise RuntimeError("Phone rejected the import. Check storage and key format.")
        if any(line == other + b" READY" for other in PROTOCOLS.values() if other != protocol):
            raise RuntimeError("Provider mismatch. Check Settings > AI and --provider.")
    if expected == b"READY":
        raise RuntimeError("Phone not ready. Tap Import key by USB in Settings > AI and try again.")
    raise RuntimeError("No confirmation. Check the phone for Key saved before trying again.")


def wait_for_import(port, provider, seconds):
    port.reset_input_buffer()
    await_status(port, PROTOCOLS[provider], b"READY", seconds)


def provision(port, key, provider="openai"):
    protocol = PROTOCOLS[provider]
    pattern = r"(?:AIza|AQ\.)[A-Za-z0-9_.-]+" if provider == "gemini" else r"sk-[A-Za-z0-9_-]+"
    if not 20 <= len(key) <= 256 or not re.fullmatch(pattern, key):
        raise ValueError("Invalid key format for this provider.")
    # The phone can cancel or expire while the hidden prompt is open.
    wait_for_import(port, provider, 10)
    payload = protocol + b" " + key.encode("ascii") + b"\n"
    if port.write(payload) != len(payload):
        raise RuntimeError("USB write failed. Start a fresh import.")
    port.flush()
    await_status(port, protocol, b"OK", 8)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", nargs="?", help="USB serial port (default: detect one Jstn OS phone)")
    parser.add_argument("--provider", choices=PROTOCOLS, default="openai")
    args = parser.parse_args()
    if not sys.stdin.isatty():
        parser.error("Run in an interactive terminal.")
    name = "Google Gemini" if args.provider == "gemini" else "OpenAI"
    try:
        with open_phone(args.port or detect_phone()) as port:
            print(f"On the phone, select Settings > AI > Provider > {name}, then Import key by USB.")
            print("Waiting up to 60 seconds. Paste only at the hidden prompt.")
            wait_for_import(port, args.provider, 60)
            print("Phone ready. The phone saves this key unencrypted.")
            with warnings.catch_warnings():
                warnings.simplefilter("error", getpass.GetPassWarning)
                key = getpass.getpass(f"{name} project key (hidden): ")
            provision(port, key, args.provider)
    except KeyboardInterrupt:
        parser.exit(1, "Import interrupted by user.\n")
    except (getpass.GetPassWarning, EOFError):
        parser.exit(1, "Cannot read a hidden key. Run in an interactive terminal.\n")
    except OSError:
        parser.exit(1, "USB communication failed. Check the cable and restart the import.\n")
    except (ValueError, RuntimeError) as error:
        parser.exit(1, str(error) + "\n")
    print("Phone confirmed key storage. API access has not been tested.")


if __name__ == "__main__":
    main()
