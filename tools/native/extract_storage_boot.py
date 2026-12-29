"""Expose the actual current storage initializer to a narrow fake-SDK fixture.

Temporary test seam until the shared runtime extraction in 003-14. No maintained
copy of production orchestration: configure regenerates this from main.cpp.
"""
from pathlib import Path
import sys

source, output = map(Path, sys.argv[1:])
text = source.read_text()
start = "bool initializeSmsStorage() {"
stop = "\nrecords::Status refreshSmsHistory("
if text.count(start) != 1 or text.count(stop) != 1:
    raise RuntimeError("Storage initializer seam moved; review fixture extraction")
first = text.index(start)
last = text.index(stop, first)
body = text[first:last].strip()
if not body.endswith("}"):
    raise RuntimeError("Unexpected storage initializer boundary")
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text("// Generated test view of the actual main.cpp initializer.\n" + body + "\n")
