"""Check the staged native component graph and actual compiler dependencies."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import sys


class BoundaryError(ValueError):
    pass


STANDARD_HEADERS = set("""
algorithm array atomic bitset cassert cctype cerrno cfenv cfloat chrono cinttypes
ciso646 climits clocale cmath codecvt complex condition_variable csetjmp csignal
cstdarg cstdbool cstddef cstdint cstdio cstdlib cstring ctgmath ctime cuchar cwchar
cwctype deque exception forward_list fstream functional future initializer_list
iomanip ios iosfwd iostream istream iterator limits list locale map memory mutex
new numeric ostream queue random ratio regex scoped_allocator set sstream stack
stdexcept streambuf string strstream system_error thread tuple type_traits
typeindex typeinfo unordered_map unordered_set utility valarray vector
assert.h ctype.h errno.h fenv.h float.h inttypes.h iso646.h limits.h locale.h
math.h setjmp.h signal.h stdarg.h stdbool.h stddef.h stdint.h stdio.h stdlib.h
string.h tgmath.h time.h uchar.h wchar.h wctype.h
""".split())
SDK_HEADER = re.compile(
    r"^(Arduino|Wire|SPI|SD|nvs|sdkconfig)\.h$|^(esp_|Adafruit_|GxEPD)|"
    r"^(driver|freertos|soc|hal|esp32s3)/")
PLATFORM_CONDITION = re.compile(
    r"\b(ARDUINO\w*|ESP\w*|CONFIG_\w*|BOARD_\w*|RASPBERRY_PI\w*|RPI_\w*|ATLAS_PI\w*|__linux__|__APPLE__|"
    r"__aarch64__|__arm__|__x86_64__|_WIN32|FREERTOS\w*)\b")
COMMENT_OR_STRING = re.compile(
    r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)


def uncomment(text):
    return COMMENT_OR_STRING.sub(
        lambda m: "\n" * m[0].count("\n") + " "
        if m[0].startswith(("//", "/*")) else m[0], text)


def local_file(root, name):
    path = (root / name).resolve()
    if Path(name).is_absolute() or ".." in Path(name).parts:
        raise BoundaryError("Component paths must be relative: " + name)
    if not path.is_relative_to(root) or not path.is_file():
        raise BoundaryError("Missing or external component file: " + name)
    return path


def closure(name, components):
    result = {name}
    for dependency in components[name]["requires"]:
        result.update(closure(dependency, components))
    return result


def check_source(root, manifest):
    root = Path(root).resolve()
    components = manifest["components"]
    owners = {}
    for name, item in components.items():
        if item["kind"] not in {"pure", "contract", "service", "provider"}:
            raise BoundaryError("Unknown component kind: " + name)
        if "removal_task" in item:
            raise BoundaryError("Unresolved transition: " + name)
        if item.get("system_headers") and item["kind"] != "provider":
            raise BoundaryError("Native system headers require a provider target")
        if item["kind"] == "pure":
            if set(item.get("link_symbols", {})) != set(item["sources"]):
                raise BoundaryError("Link check must reference every pure source: " + name)
            for expression in item["link_symbols"].values():
                if not re.fullmatch(r"&[A-Za-z_][A-Za-z_0-9:]*", expression):
                    raise BoundaryError("Invalid link symbol: " + expression)
        for filename in item["sources"] + item["headers"]:
            local_file(root, filename)
            if filename in owners:
                raise BoundaryError("Duplicate file ownership: " + filename)
            if filename.startswith("platform/"):
                raise BoundaryError("Concrete platform file in component: " + filename)
            owners[filename] = name

    active = set()
    done = set()

    def visit(name):
        if name in active:
            raise BoundaryError("Component dependency cycle: " + name)
        if name in done:
            return
        active.add(name)
        for dependency in components[name]["requires"]:
            if dependency not in components:
                raise BoundaryError("Unknown dependency: " + dependency)
            if components[name]["kind"] in {"pure", "contract"} and \
                    components[dependency]["kind"] not in {"pure", "contract"}:
                raise BoundaryError("Pure target depends on service/provider: " + name)
            if components[name]["kind"] == "service" and \
                    components[dependency]["kind"] not in {"pure", "contract", "service"}:
                raise BoundaryError("Portable service depends on concrete target: " + name)
            visit(dependency)
        active.remove(name)
        done.add(name)

    for name in components:
        visit(name)

    if manifest.get("include_exceptions"):
        raise BoundaryError("Platform include exceptions are no longer permitted")
    if manifest.get("test_only_transitions"):
        raise BoundaryError("Test-only transitions are no longer permitted")

    edges = set()
    used = {name: set() for name in components}
    for filename, owner in owners.items():
        text = uncomment((root / filename).read_text())
        for directive, body in re.findall(r"^\s*#\s*(if|ifdef|ifndef|elif)\b([^\n]*)", text, re.M):
            condition = PLATFORM_CONDITION.search(body)
            if condition and not (components[owner]["kind"] == "provider" and
                                  condition[0] in {"__linux__", "__APPLE__"}):
                raise BoundaryError("Platform conditional in monitored source: " + filename)
        for body in re.findall(r"^\s*#\s*include\s+([^\n]+)", text, re.M):
            match = re.fullmatch(r'[<"]([^>"\n]+)[>"]\s*', body)
            if not match:
                raise BoundaryError("Nonliteral include in " + filename)
            include = match[1]
            if SDK_HEADER.search(include):
                raise BoundaryError("SDK include in " + filename + ": " + include)
            candidates = [root / include]
            if body.startswith('"'):
                candidates.insert(0, (root / filename).parent / include)
            resolved = next((p.resolve() for p in candidates if p.is_file()), None)
            if resolved:
                if not resolved.is_relative_to(root):
                    raise BoundaryError("External quoted include in " + filename)
                target = resolved.relative_to(root).as_posix()
                if target not in owners:
                    raise BoundaryError("Unowned project header: " + target)
                edge = (filename, target)
                edges.add(edge)
                if owners[target] != owner:
                    used[owner].add(owners[target])
            elif include not in STANDARD_HEADERS | set(components[owner].get("system_headers", [])):
                raise BoundaryError("Unapproved system include in " + filename + ": " + include)
    for name, dependencies in used.items():
        if dependencies != set(components[name]["requires"]):
            raise BoundaryError("Declared/include dependencies differ for " + name +
                                ": used=" + str(sorted(dependencies)))

    contracts = {}
    if not manifest.get("contract_revision"):
        raise BoundaryError("Missing contract revision")
    for item in manifest["contracts"]:
        filename = item["path"]
        if filename not in owners:
            raise BoundaryError("Unowned contract: " + filename)
        actual = hashlib.sha256((root / filename).read_bytes()).hexdigest()
        if actual != item["sha256"]:
            raise BoundaryError("Contract revision bytes changed: " + filename)
        contracts[filename] = actual
    return {"owners": owners, "include_edges": sorted(edges),
            "contracts": contracts, "components": list(components)}


def read_targets(path):
    targets, headers, probes = {}, {}, {}
    for line in Path(path).read_text().splitlines():
        fields = line.split("\t")
        if fields[0] == "target":
            targets[fields[1]] = {"type": fields[2], "source": set(),
                                  "link": set(), "include": set()}
        elif fields[0] in {"source", "link", "include"}:
            targets[fields[1]][fields[0]].add(fields[2])
        elif fields[0] == "header":
            headers[fields[1]] = fields[2]
        elif fields[0] == "probe":
            probes[fields[1]] = {"component": fields[2], "source": fields[3]}
        else:
            raise BoundaryError("Invalid actual target metadata")
    return targets, headers, probes


def check_targets(root, manifest, actual):
    targets, headers, probes = actual
    expected_names = set(manifest["components"]) | {"atlas_header_checks"}
    expected_names.update("atlas_link_" + name.removeprefix("atlas_")
                          for name, item in manifest["components"].items() if item["kind"] == "pure")
    if set(targets) != expected_names:
        raise BoundaryError("Unexpected or missing monitored CMake target")
    for name, item in manifest["components"].items():
        expected = {str(root / p) for p in item["sources"] + item["headers"]}
        target = targets[name]
        kind = "STATIC_LIBRARY" if item["sources"] else "INTERFACE_LIBRARY"
        if target["source"] != expected or target["link"] != set(item["requires"]) or \
                target["include"] != {str(root)} or target["type"] != kind:
            raise BoundaryError("Actual CMake target violates declaration: " + name)
    expected_headers = {p for item in manifest["components"].values() for p in item["headers"]}
    if set(headers.values()) != expected_headers or len(headers) != len(expected_headers) or \
            targets["atlas_header_checks"]["source"] != set(headers) or \
            targets["atlas_header_checks"]["type"] != "OBJECT_LIBRARY" or \
            targets["atlas_header_checks"]["link"] or \
            targets["atlas_header_checks"]["include"] != {str(root)}:
        raise BoundaryError("Standalone header coverage mismatch")
    expected_probes = expected_names - set(manifest["components"]) - {"atlas_header_checks"}
    if set(probes) != expected_probes:
        raise BoundaryError("Pure target link coverage mismatch")
    for name, item in probes.items():
        if targets[name]["link"] != {item["component"]} or \
                targets[name]["source"] != {item["source"]} or \
                targets[name]["type"] != "EXECUTABLE" or \
                targets[name]["include"] != {str(root)}:
            raise BoundaryError("Unapproved link probe dependency: " + name)


def check_compiler(root, manifest, source_report, actual, commands):
    targets, headers, probes = actual
    owners = source_report["owners"]
    checked = 0
    seen = set()
    for entry in commands:
        directory = Path(entry["directory"])
        def absolute(filename):
            return (directory / filename).resolve()
        args = entry.get("arguments") or shlex.split(entry["command"])
        output = args[args.index("-o") + 1]
        match = re.search(r"(?:^|/)CMakeFiles/([^/]+)\.dir/", output)
        name = match[1] if match else ""
        if any("tests/fakes" in arg for arg in args) and name != "atlas_test_storage":
            raise BoundaryError("Fake SDK include leaked into " + name)
        if any("native/mount_fakes" in arg for arg in args) and name != "atlas_mount_check":
            raise BoundaryError("Fake SDK include leaked into " + name)
        if name not in targets:
            continue
        source = absolute(entry["file"])
        if str(source) not in targets[name]["source"]:
            raise BoundaryError("Unlisted compilation input: " + str(source))
        if name in manifest["components"]:
            owner = name
        elif name == "atlas_header_checks":
            owner = owners[headers[str(source)]]
        else:
            owner = probes[name]["component"]
        allowed = closure(owner, manifest["components"])
        for index, arg in enumerate(args):
            if arg in {"-include", "-imacros"}:
                raise BoundaryError("Injected header in monitored target")
            if arg.startswith("-D") and PLATFORM_CONDITION.search(arg[2:]):
                raise BoundaryError("Platform define in monitored target")
            if arg.startswith("-I") and arg != "-I":
                if absolute(arg[2:]) != root:
                    raise BoundaryError("Unapproved include directory: " + arg)
            if arg.startswith("-isystem") and arg != "-isystem":
                raise BoundaryError("System include override in " + name)
            if arg in {"-I", "-isystem"} and absolute(args[index + 1]) != root:
                raise BoundaryError("Unapproved include directory in " + name)
        command = []
        skip = False
        for arg in args:
            if skip:
                skip = False
                continue
            if arg in {"-o", "-MF", "-MT", "-MQ"}:
                skip = True
            elif arg not in {"-c", "-MD", "-MMD", "-MP"}:
                command.append(arg)
        run = subprocess.run(command + ["-MM", "-MT", "atlas"], cwd=entry["directory"],
                             capture_output=True, text=True, timeout=60)
        if run.returncode:
            raise BoundaryError("Compiler dependency check failed: " + source.name + "\n" + run.stderr)
        output = run.stdout.replace("\\\n", " ").split(":", 1)[1]
        for filename in shlex.split(output):
            path = absolute(filename)
            if path == source:
                continue
            if not path.is_relative_to(root):
                raise BoundaryError("External non-system compiler dependency: " + str(path))
            relative = path.relative_to(root).as_posix()
            if relative not in owners or owners[relative] not in allowed:
                raise BoundaryError("Compiler reached undeclared header: " + relative)
        seen.add((name, str(source)))
        checked += 1
    expected = {(name, path) for name, item in targets.items() for path in item["source"]
                if path.endswith(".cpp")}
    if seen != expected:
        raise BoundaryError("Missing monitored compiler command")
    return checked


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-dir", required=True, type=Path)
    parser.add_argument("--manifest", required=True, type=Path)
    parser.add_argument("--targets", type=Path)
    parser.add_argument("--compile-commands", type=Path)
    parser.add_argument("--report", required=True, type=Path)
    args = parser.parse_args()
    try:
        root = args.source_dir.resolve()
        manifest = json.loads(args.manifest.read_text())
        report = check_source(root, manifest)
        if args.targets:
            actual = read_targets(args.targets)
            check_targets(root, manifest, actual)
            report["compiler_units_checked"] = check_compiler(
                root, manifest, report, actual, json.loads(args.compile_commands.read_text()))
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n")
        print("PASS native boundaries: " + str(len(report["components"])) + " components, " +
              str(len(report["contracts"])) + " pinned contracts")
        return 0
    except (BoundaryError, OSError, KeyError, json.JSONDecodeError, subprocess.TimeoutExpired) as error:
        print("FAIL native boundaries: " + str(error), file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
