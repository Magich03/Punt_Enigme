"""Embed a binary file as a null-terminated C byte array."""
import argparse
from pathlib import Path
import re

def encode(data, name):
    if not re.fullmatch(r"[A-Za-z_][A-Za-z_0-9]*", name):
        raise ValueError("Invalid C identifier")
    result = "static unsigned char " + name + "[] = {\n    "
    for index, value in enumerate(data):
        result += f"0x{value:02x},"
        if index % 20 == 19:
            result += "\n    "
    return result + "0x00\n};\n"

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("symbol")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(encode(args.input.read_bytes(), args.symbol), encoding="ascii")

if __name__ == "__main__":
    main()
