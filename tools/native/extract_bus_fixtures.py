"""Compile exact source fragments while full runtime/SDK composition is still pending."""
import argparse
from pathlib import Path
import re


def function(text, signature):
    start = text.index(signature)
    brace = text.index("{", start)
    depth = 0
    token = r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[{}]'
    for match in re.finditer(token, text[brace:], re.S):
        if match[0] == "{":
            depth += 1
        elif match[0] == "}":
            depth -= 1
            if depth == 0:
                return text[start:brace + match.end()]
    raise ValueError("Unbalanced fixture function " + signature)


def generate(root, output):
    output.mkdir(parents=True, exist_ok=True)
    bindings = []
    for name in ("main", "input_probe", "cellular_probe"):
        text = (root / "firmware/src" / (name + ".cpp")).read_text()
        body = function(text, "void setup()")
        old = "Wire.begin(board::i2cSda, board::i2cScl);\n  Wire.setTimeOut(25);"
        new = "board::initializeI2c(board_bus::i2c());"
        if body.count(old) == 1:
            fragment = old
        elif body.count(new) == 1:
            fragment = new
        elif name == "main" and "runtime::start<NativeRuntimeBinding>()" in body:
            startup = function((root / "firmware/src/os/runtime.h").read_text(), "void start()")
            call = "Native::initializeI2c(Native::i2c());"
            if startup.count(call) != 1:
                raise ValueError("Review shared runtime I2C startup seam")
            fragment = call.replace("Native::initializeI2c", "board::initializeI2c").replace("Native::i2c", "board_bus::i2c")
        else:
            raise ValueError("Review actual I2C startup seam: " + name)
        bindings.append("void fixture_" + name + "() {\n  " + fragment + "\n}\n")
    include = '#include "platform/i2c_bus.h"\n' if (root / 'firmware/src/platform/i2c_bus.h').exists() else ''
    (output / "bus-startup.inc").write_text(include + "\n".join(bindings))
    text = (root / "firmware/src/storage_probe.cpp").read_text()
    functions = [function(text, signature) for signature in
                 ("void releaseCard()", "void inspectIdleResponse(uint32_t hz)", "void initCard()", "void readSector()")]
    (output / "bus-storage.inc").write_text("\n\n".join(functions) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    generate(args.root, args.output)
