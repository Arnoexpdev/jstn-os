"""Run the shared OS across fresh processes using synthetic private storage."""
from pathlib import Path
import subprocess
import sys
import tempfile


def run(*commands, success=True):
    result = subprocess.run([sys.argv[1], *paths], input='\n'.join(commands) + '\n',
                            text=True, capture_output=True, timeout=15)
    if (result.returncode == 0) != success:
        raise RuntimeError(result.stderr + result.stdout)
    return result.stdout


with tempfile.TemporaryDirectory() as directory:
    paths = [Path(directory).resolve() / name for name in ('blobs', 'records')]
    for path in paths:
        path.mkdir(mode=0o700)
    assert 'Devices unavailable, local input ready' in run('check-devices')
    assert 'Devices unavailable, local input ready' in run('tick', 'check-devices')
    assert 'New SMS selection=0 contacts=0' in run('key enter', 'key n')
    output = run('tap 192 54', 'tap 60 12', 'tap 197 54', 'key back', 'tap 100 300')
    assert [line.split(' selection=')[0] for line in output.splitlines() if ' selection=' in line] == [
        'Home', 'Notification shade', 'Power', 'Notification shade', 'Home'], output
    cell = paths[0] / 'cell_power.blob'
    output = run('key q', 'tap 100 200', 'key back', 'tick')
    assert cell.read_bytes() == b'\x00' and 'Notification shade' in output, output
    run('tap 30 170', 'tap 30 80', 'tap 30 200')
    assert cell.read_bytes() == b'\x01'
    output = run('fail-frame', 'tick', 'fixture-sms 1', 'metrics')
    assert 'failed=1' in output and 'unread=1' in output and 'state=unavailable' in output
    output = run('key enter', 'fail-frame', 'key enter')
    assert 'Conversation selection=0 contacts=0 messages=1 unread=1' in output, output
    output = run('key enter', 'key enter', 'key enter', 'key d', 'key enter',
                 'key d', 'key s', 'key enter')
    assert 'Message selection=0 contacts=0 messages=1 unread=0' in output, output
    assert 'Messages selection=0 contacts=0 messages=0' in output, output
    keys = 's enter n enter a enter enter 1 2 3 4 5 6 7 8 9 0 enter enter'
    output = run(*('key ' + key for key in keys.split()))
    assert 'Contact selection=1 contacts=1' in output, output
    output = run('key s', 'key enter')
    assert 'Contacts selection=1 contacts=1 messages=0' in output, output
    for index, name in enumerate(('Messages', 'Contacts', 'Settings', 'Phone', 'Notes', 'Maps', 'Extras')):
        output = run(*(['key s'] * index), 'key enter', 'key back')
        assert name + ' selection=' in output and output.splitlines()[-1].startswith('Home'), output
    # Home launches on release. The first tap still belongs to the old frame.
    output = run('tap 197 54', 'tap 120 300', 'tap 120 90', 'tap 120 90', 'key enter', 'tap 120 270',
                 'key back', 'key back')
    assert [line.split(' selection=')[0] for line in output.splitlines() if ' selection=' in line] == [
        'Home', 'Extras', 'Extras', 'Dice', 'Dice', 'Dice', 'Extras', 'Home'], output
    for y, title in enumerate(('Cellular', 'Wi-Fi & Bluetooth', 'Battery', 'Date & Time',
                               'System Statistics', 'Hardware Diagnostics')):
        output = run('tap 30 170', f'tap 30 {80 + 37*y}', 'key back', 'key back')
        assert title + ' selection=2' in output and output.splitlines()[-1].startswith('Home'), output
    # Each run boots a fresh runtime against the same private directory.
    note = paths[0] / 'note_v1_0.blob'
    run('tap 40 260', 'key n', 'key A', 'key enter', 'key B', 'key enter', 'key enter')
    assert note.read_bytes() == b'A'.ljust(31, b'\0') + b'B'.ljust(321, b'\0')
    run('tap 40 260', 'key enter', 'key e', 'key C', 'key enter', 'key D', 'tap 165 290')
    edited = b'AC'.ljust(31, b'\0') + b'BD'.ljust(321, b'\0')
    assert note.read_bytes() == edited
    run('tap 40 260', 'tap 36 80', 'key d', 'key back')
    assert note.read_bytes() == edited
    run('tap 40 260', 'key enter', 'key d', 'key enter')
    assert note.read_bytes() == b'\0'
    output = run('tap 30 85', 'tap 20 48')
    assert 'Messages selection=0' in output and output.splitlines()[-1].startswith('Home')
    output = run(*('fixture-sms ' + str(i) for i in range(2, 9)),
                 'key enter', 'key enter', 'key enter', 'key d', 'key s', 'key enter', 'key back')
    assert 'Message selection=0 contacts=1 messages=7 unread=4' in output, output
    assert 'Messages selection=0 contacts=1 messages=6 unread=3' in output, output
    assert 'messages=6 unread=3' in run('tick')
    output = run('key enter', 'key enter')
    assert 'Conversation selection=0 contacts=1 messages=6 unread=1' in output, output
    run('tap -1 0', success=False)
