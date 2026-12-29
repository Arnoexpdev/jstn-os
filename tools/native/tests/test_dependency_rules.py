"""Negative checks for dependency enforcement, using isolated synthetic files."""
import copy
import hashlib
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import file_map
from check_dependencies import BoundaryError, check_source, check_targets, check_compiler


class FileMapTests(unittest.TestCase):
    def test_baseline_disposition(self):
        self.assertEqual(file_map.render(), file_map.OUTPUT.read_text())


class DependencyRulesTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.project = Path(self.temp.name)
        self.root = self.project / "firmware/src"
        self.root.mkdir(parents=True)
        tasks = self.project / "versions/003/tasks"
        tasks.mkdir(parents=True)
        (tasks / "003-07.md").write_text("Legacy storage separation\n")
        self.write("a.h", "#pragma once\n#include <cstdint>\nint probe();\n")
        self.write("a.cpp", '#include "a.h"\nint probe() { return 0; }\n')
        self.manifest = {
            "contract_revision": "test-r1", "include_exceptions": [],
            "components": {"atlas_a": {"kind": "pure", "sources": ["a.cpp"],
                "headers": ["a.h"], "requires": [], "link_symbols": {"a.cpp": "&probe"}}},
            "contracts": [{"path": "a.h", "sha256": self.digest("a.h")}],
        }

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)

    def digest(self, name):
        return hashlib.sha256((self.root / name).read_bytes()).hexdigest()

    def test_clean_source_and_comments_pass(self):
        with (self.root / "a.h").open("a") as out:
            out.write("/* #include <Arduino.h> */\n// #include <Wire.h>\n")
        self.manifest["contracts"][0]["sha256"] = self.digest("a.h")
        result = check_source(self.root, self.manifest)
        self.assertEqual(result["components"], ["atlas_a"])

    def test_inactive_sdk_include_fails(self):
        self.write("extra.h", "#if 0\n#include <esp_sleep.h>\n#endif\n")
        self.manifest["components"]["atlas_a"]["headers"].append("extra.h")
        with self.assertRaisesRegex(BoundaryError, "SDK include"):
            check_source(self.root, self.manifest)

    def test_contract_byte_change_fails(self):
        with (self.root / "a.h").open("a") as out:
            out.write("\n")
        with self.assertRaisesRegex(BoundaryError, "Contract revision bytes changed"):
            check_source(self.root, self.manifest)

    def test_cycle_fails(self):
        item = copy.deepcopy(self.manifest["components"]["atlas_a"])
        item.update(sources=["b.cpp"], headers=["b.h"], requires=["atlas_a"],
                    link_symbols={"b.cpp": "&probe_b"})
        self.write("b.h", "int probe_b();\n")
        self.write("b.cpp", '#include "a.h"\nint probe_b() { return 0; }\n')
        self.manifest["components"]["atlas_b"] = item
        self.manifest["components"]["atlas_a"]["requires"] = ["atlas_b"]
        with self.assertRaisesRegex(BoundaryError, "cycle"):
            check_source(self.root, self.manifest)

    def test_closed_transitions_and_board_flags(self):
        component = self.manifest["components"]["atlas_a"]
        for key, value in (("kind", "transition"), ("removal_task", "003-29")):
            with self.subTest(key=key):
                original = component.copy()
                component[key] = value
                with self.assertRaises(BoundaryError):
                    check_source(self.root, self.manifest)
                component.clear()
                component.update(original)
        self.write("a.h", "#ifdef ATLAS_PI3\n#endif\n")
        with self.assertRaisesRegex(BoundaryError, "Platform conditional"):
            check_source(self.root, self.manifest)

    def test_platform_header_and_old_exception_are_rejected(self):
        self.write("platform/nvs_store.h", "#include <stddef.h>\n")
        self.manifest["components"]["atlas_legacy"] = {
            "kind": "service", "sources": [], "headers": ["platform/nvs_store.h"],
            "requires": []}
        with self.assertRaisesRegex(BoundaryError, "Concrete platform file"):
            check_source(self.root, self.manifest)
        del self.manifest["components"]["atlas_legacy"]
        self.manifest["include_exceptions"] = [{"source": "a.cpp",
            "include": "platform/nvs_store.h", "removal_task": "003-07"}]
        with self.assertRaisesRegex(BoundaryError, "exceptions are no longer permitted"):
            check_source(self.root, self.manifest)

    def actual(self):
        generated = str(self.project / "build/header.cpp")
        probe = str(self.project / "build/probe.cpp")
        targets = {
            "atlas_a": {"type": "STATIC_LIBRARY", "source": {str(self.root / p) for p in ["a.cpp", "a.h"]},
                        "link": set(), "include": {str(self.root)}},
            "atlas_header_checks": {"type": "OBJECT_LIBRARY", "source": {generated},
                                    "link": set(), "include": {str(self.root)}},
            "atlas_link_a": {"type": "EXECUTABLE", "source": {probe},
                             "link": {"atlas_a"}, "include": {str(self.root)}},
        }
        return targets, {generated: "a.h"}, {"atlas_link_a": {"component": "atlas_a", "source": probe}}

    def test_actual_link_change_fails(self):
        actual = self.actual()
        check_targets(self.root, self.manifest, actual)
        actual[0]["atlas_a"]["link"].add("arduino")
        with self.assertRaisesRegex(BoundaryError, "Actual CMake target violates"):
            check_targets(self.root, self.manifest, actual)

    def test_portable_service_and_pure_boundaries_reject_concrete_dependencies(self):
        self.write("provider.h", "#pragma once\n")
        self.manifest["components"]["atlas_backend"] = {
            "kind": "provider", "sources": [], "headers": ["provider.h"],
            "requires": []}
        component = self.manifest["components"]["atlas_a"]
        component.update(kind="service", requires=["atlas_backend"])
        with self.assertRaisesRegex(BoundaryError, "Portable service depends"):
            check_source(self.root, self.manifest)
        self.manifest["components"]["atlas_backend"]["kind"] = "service"
        component["kind"] = "pure"
        with self.assertRaisesRegex(BoundaryError, "Pure target depends"):
            check_source(self.root, self.manifest)

    def test_fake_include_in_compile_command_fails(self):
        command = ["c++", "-I" + str(self.root), "-I/tmp/tests/fakes", "-o",
                   "CMakeFiles/atlas_a.dir/a.cpp.o", "-c", str(self.root / "a.cpp")]
        entry = {"file": str(self.root / "a.cpp"), "directory": str(self.project), "arguments": command}
        with self.assertRaisesRegex(BoundaryError, "Fake SDK include leaked"):
            check_compiler(self.root, self.manifest, check_source(self.root, self.manifest),
                           self.actual(), [entry])
        entry["arguments"][2] = "-I/tmp/native/mount_fakes"
        with self.assertRaisesRegex(BoundaryError, "Fake SDK include leaked"):
            check_compiler(self.root, self.manifest, check_source(self.root, self.manifest),
                           self.actual(), [entry])


if __name__ == "__main__":
    unittest.main()
