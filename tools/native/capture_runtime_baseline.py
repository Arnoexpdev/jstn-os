"""Capture pre-refactor runtime code/profile inventory without integrating M3.

This is preprocessing and lexical inventory, not an executed runtime trace.
Private output contains exact setup/loop variants for subsequent fake-hook replay.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
from extract_bus_fixtures import function


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def inventory(text):
    # Remove comments and literals before identifying lexical call sites.
    clean = re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'',
                   ' ', text, flags=re.S)
    calls = re.findall(r'\b([A-Za-z_]\w*(?:(?:::|\.)[A-Za-z_]\w*)*)\s*\(', clean)
    keywords = {'if', 'for', 'while', 'switch', 'sizeof', 'static_cast', 'setup', 'loop'}
    return [call for call in calls if call not in keywords]


def capture(root, config, entries, output):
    source = (root / 'firmware/src/main.cpp').read_text()
    startup = function(source, 'void setup()')
    tick = function(source, 'void loop()')
    metadata = {row['profile']: row for row in json.loads(entries.read_text())}
    profiles = {}
    output.mkdir(parents=True, exist_ok=True)
    for section, values in json.loads(config.read_text()):
        if not section.startswith('env:'):
            continue
        name = section[4:]
        if name not in metadata:
            raise ValueError('Missing previously verified profile entry: ' + name)
        if metadata[name]['entry'] != 'main':
            continue
        values = dict(values)
        flags = values.get('build_flags', [])
        if isinstance(flags, str):
            flags = [flags]
        argv = [arg for part in flags for arg in shlex.split(part)]
        definitions = [arg for arg in argv if arg.startswith('-D') or arg.startswith('-U')]
        # No headers or SDK required. This does not compile/type-check functions.
        command = ['c++', '-std=c++11', '-E', '-P', '-x', 'c++'] + definitions + ['-']
        result = subprocess.run(command, input=startup + '\n' + tick, text=True,
                                capture_output=True, timeout=30)
        if result.returncode:
            raise RuntimeError(name + ': ' + result.stderr)
        variant = result.stdout
        actual_start = function(variant, 'void setup()')
        actual_tick = function(variant, 'void loop()')
        (output / (name + '.cpp')).write_text(variant)
        profiles[name] = {
            'defines': definitions,
            'setup_sha256': digest(actual_start),
            'tick_sha256': digest(actual_tick),
            'setup_lexical_calls': inventory(actual_start),
            'tick_lexical_calls': inventory(actual_tick),
            'tick_return_count': len(re.findall(r'\breturn\s*;', actual_tick)),
            'preprocess_command': command,
        }
    expected = {name for name, row in metadata.items() if row['entry'] == 'main'}
    if set(profiles) != expected:
        raise ValueError('Main profile inventory mismatch')
    result = {
        'scope': 'preprocessing/lexical inventory only; no execution or M3 integration',
        'main_sha256': digest(source),
        'setup_source_sha256': digest(startup),
        'tick_source_sha256': digest(tick),
        'profiles': profiles,
    }
    (output / 'runtime-baseline.json').write_text(json.dumps(result, indent=2) + '\n')
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path)
    parser.add_argument('resolved_profiles', type=Path)
    parser.add_argument('verified_entries', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    result = capture(args.root, args.resolved_profiles, args.verified_entries, args.output)
    print('Captured', len(result['profiles']), 'main profile variants; no runtime execution claimed')
