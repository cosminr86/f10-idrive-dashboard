# SPDX-License-Identifier: GPL-3.0-only
"""The layout of the page without building anything: open the editor, and put a saved layout.json into an app that is
already built (apps/car-f10/make_layout.py makes the pictures, the description and plan.cfg again)."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CURRENT = ROOT / "apps/car-f10/panel/layout.json"
ORIGINAL = ROOT / "apps/car-f10/panel/layout.default.json"   # only in a release package
EDITOR = ROOT / "editor/editor.py"
EDITOR_PAGE = ROOT / "editor/EDITOR.html"
MAKE = ROOT / "apps/car-f10/make_layout.py"
# what the editor's Save writes; a file with none of these is something else
KEYS = {"values", "texts", "removed", "order", "app_name", "drive_side", "car", "ring", "dpf", "tire0", "tire1", "tire2", "tire3", "cabin",
        "water", "oil", "gearbox", "gear", "battery", "exhaust"}

FIRST_APP_VALUES = 18   # the values v1.0 to v1.2 can show (page/plan_types.hpp, up to kTireT3)


class LayoutError(Exception):
    pass


def run(script, *arguments):
    """a script of this folder with the same Python; its output, or LayoutError with it"""
    done = subprocess.run([sys.executable, "-X", "utf8", "-B", str(script), *map(str, arguments)], capture_output=True,
                          encoding="utf-8", errors="replace", creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if done.returncode:
        raise LayoutError((done.stderr or done.stdout or f"exit code {done.returncode}").strip())
    return done.stdout.strip()


def open_editor():
    """makes EDITOR.html with the current layout in it and returns its path"""
    run(EDITOR)
    return EDITOR_PAGE


def read(source):
    try:
        text = Path(source).read_text(encoding="utf-8-sig")
        data = json.loads(text)
    except (OSError, ValueError) as e:
        raise LayoutError(f"Cannot read {Path(source).name}: {e}")
    if not isinstance(data, dict) or not KEYS & set(data):
        raise LayoutError(f"{Path(source).name} is not a layout saved by the editor.")
    return text


def supported(plan, payload):
    """LayoutError when the plan shows values the built app does not know: its page would refuse the whole plan. An app
    built before v1.3 knows the first 18; the identifier table that was built with it tells the two apart"""
    table = payload / "dpf-dids.cfg"
    if not table.is_file() or any(line.startswith("rpm ") for line in table.read_text(encoding="utf-8").splitlines()):
        return
    shown = [int(line.split()[1]) for line in plan.read_text(encoding="ascii").splitlines() if line.startswith("value ")]
    if any(number >= FIRST_APP_VALUES for number in shown):
        raise LayoutError("This layout has values the built app cannot show yet (psi, miles, boost, engine speed and other "
                          "engine values). Take them out, or build the app from the current sources (docs/BUILD.md).")


def apply(source, payload):
    """puts the layout into the built app in the folder payload; on any problem nothing changes"""
    payload = Path(payload)
    if not (payload / "libCarF10.so").is_file():
        raise LayoutError(f"There is no built app in {payload}. Build it first (docs/BUILD.md).")
    text = read(source)
    before = CURRENT.read_bytes() if CURRENT.is_file() else None
    with tempfile.TemporaryDirectory() as tmp:
        try:
            CURRENT.write_bytes(text.encode("utf-8"))
            report = run(MAKE, "--out", tmp)
            supported(Path(tmp) / "plan.cfg", payload)
        except BaseException:
            if before is None:
                CURRENT.unlink(missing_ok=True)
            else:
                CURRENT.write_bytes(before)
            raise
        for made in Path(tmp).iterdir():
            shutil.copyfile(made, payload / made.name)
    return report
