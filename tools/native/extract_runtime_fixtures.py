"""Compile the actual entry bodies against private host hooks before extraction."""
import argparse
import configparser
import json
from pathlib import Path
import re
import shlex
from extract_bus_fixtures import function


def profiles(root):
    config = configparser.ConfigParser(interpolation=None)
    config.read(root / 'firmware/products/t-deck-pro/profiles.ini')

    def value(section, key):
        if key not in config[section]:
            parent = config[section].get('extends')
            return value(parent, key) if parent else ''
        text = config[section][key]
        return re.sub(r'\$\{([^}]+)\.([^}.]+)\}',
                      lambda m: value(m[1], m[2]), text)

    result = {}
    for section in config.sections():
        source_filter = value(section, 'build_src_filter')
        if '-<main.cpp>' in source_filter or '+<*>' not in source_filter:
            continue
        flags = shlex.split(value(section, 'build_flags'))
        result[section[4:]] = [flag[2:] for flag in flags if flag.startswith('-D')]
    if len(result) != 16 or 't-deck-pro-maps' not in result:
        raise ValueError('Review main profile set: ' + str(list(result)))
    return result


def generate(root, output):
    source = (root / 'firmware/src/main.cpp').read_text()
    output.mkdir(parents=True, exist_ok=True)
    # Both functions are copied verbatim, including all preprocessor branches.
    (output / 'runtime-entry.inc').write_text(
        function(source, 'void setup()') + '\n\n' + function(source, 'void loop()') + '\n')
    result = profiles(root)
    (output / 'profiles.json').write_text(json.dumps(result, indent=2) + '\n')
    (output / 'profiles.cmake').write_text('\n'.join(
        'set(runtime_flags_' + name.replace('-', '_') + ' [=[' + ';'.join(flags) + ']=])'
        for name, flags in result.items()) + '\nset(runtime_profiles "' + ';'.join(result) + '")\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    generate(args.root, args.output)
