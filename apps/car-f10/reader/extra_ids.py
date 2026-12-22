# SPDX-License-Identifier: GPL-3.0-only
"""Turn apps/car-f10/extra-ids.cfg into the list the reader is compiled with.

usage: python extra_ids.py extra-ids.cfg extra_ids.inc
"""
import sys
from pathlib import Path

NAMES = {"tyre0": "kTyre0", "tyre1": "kTyre1", "tyre2": "kTyre2", "tyre3": "kTyre3",
         "gearbox_oil": "kGearboxOil", "gear": "kGear"}


def read(path):
    """The (name, address, identifier) rows of the file, in its order; a mistake ends the build with its line number."""
    rows = []
    for number, line in enumerate(Path(path).read_text(encoding="utf-8-sig").splitlines(), 1):
        words = line.split("#", 1)[0].split()
        if not words:
            continue
        where = f"{Path(path).name}, line {number}"
        if len(words) != 3:
            raise SystemExit(f"{where}: expected 'name address identifier', for example 'tyre0 20 DCC1'")
        name = words[0]
        if name not in NAMES:
            raise SystemExit(f"{where}: unknown name '{name}', use one of: {', '.join(NAMES)}")
        try:
            address, identifier = int(words[1], 16), int(words[2], 16)
        except ValueError:
            raise SystemExit(f"{where}: the address and the identifier are hex numbers") from None
        if not 0 < address <= 0xFF or not 0 < identifier <= 0xFFFF:
            raise SystemExit(f"{where}: the address is 01 to FF, the identifier 0001 to FFFF")
        rows.append((name, address, identifier))
    return rows


def write(source, target):
    """Write the rows as C++ initialisers and return how many there are."""
    rows = read(source)
    text = "".join(f"{{{NAMES[name]}, 0x{address:02X}, 0x{identifier:04X}}},\n" for name, address, identifier in rows)
    Path(target).write_text(text, encoding="ascii")
    return len(rows)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    print(f"{write(sys.argv[1], sys.argv[2])} extra identifiers")
