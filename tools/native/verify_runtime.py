"""Compare executable entry traces with pre-extraction traces; never bless on check."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

SCENARIOS = 'boot boot-failure idle input usb-power quiesce-wait quiesce-timeout quiesce-ready changed wrap terminal resync standby call-power compose sms sms-storage-failure frame-complete time-apply resync-touch quiesce-wrap standby-expired'.split()


def replay(executable):
    result = {}
    for scenario in SCENARIOS:
        run = subprocess.run([str(executable), scenario], capture_output=True, text=True, timeout=20)
        if run.returncode:
            raise RuntimeError(scenario + ': ' + run.stderr)
        result[scenario] = run.stdout
    return result


def verify(executable, fixture, profile):
    expected = json.loads(fixture.read_text())['profiles'][profile]
    actual = replay(executable)
    for scenario, output in actual.items():
        digest = hashlib.sha256(output.encode()).hexdigest()
        if digest != expected[scenario]:
            raise AssertionError(profile + '/' + scenario + ': trace changed\n' + output)
    print('PASS', profile, len(actual), 'executed entry traces')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('executable', type=Path)
    parser.add_argument('fixture', type=Path)
    parser.add_argument('profile')
    args = parser.parse_args()
    verify(args.executable, args.fixture, args.profile)
