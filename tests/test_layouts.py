# SPDX-License-Identifier: GPL-3.0-only
"""The layout tools as a release package has them: only the files that go into the zip are copied to a temporary folder,
and there the editor is made and saved layouts are put into a (stand-in) built app. No QNX and no BMW files.

usage: python tests/test_layouts.py
"""
import importlib.util
import json
import shutil
import sys
import tempfile
from pathlib import Path
from zipfile import ZipFile

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "installer"))
sys.path.insert(0, str(ROOT / "tools"))
from package_release import APP  # noqa: E402

total = failed = 0


def ok(condition, label):
    global total, failed
    total += 1
    failed += not condition
    print(("  ok   " if condition else "  FAIL ") + label, flush=True)


def snapshot(folder):
    return {p.name: p.read_bytes() for p in folder.iterdir()}


with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp) / "with space/app"
    for pattern in APP:
        for path in ROOT.glob(pattern):
            if path.is_file():
                target = app / path.relative_to(ROOT)
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(path, target)
    shutil.copy2(app / "apps/car-f10/panel/layout.json", app / "apps/car-f10/panel/layout.default.json")
    spec = importlib.util.spec_from_file_location("packaged_layouts", app / "installer/layouts.py")
    layouts = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(layouts)
    payload = app / "payload"
    payload.mkdir()

    print("editor")
    page = layouts.open_editor()
    ok(page.is_file() and "Use a saved layout" in page.read_text(encoding="utf-8"), "EDITOR.html is made from the package's files")

    print("apply")
    default = layouts.ORIGINAL
    try:
        layouts.apply(default, payload)
        ok(False, "no built app: refused")
    except layouts.LayoutError:
        ok(True, "no built app: refused")
    (payload / "libCarF10.so").write_bytes(b"stand-in")
    layouts.apply(default, payload)
    made = snapshot(payload)
    ok(set(made) == {"libCarF10.so", "CarF10.xml", "CarF10_ALL_Images.zip", "CarF10_ALL_Texts.zip", "plan.cfg"},
       "the description, the pictures, the texts and the plan are made")
    ok(made["plan.cfg"].startswith(b"F10PLAN 1\n") and made["plan.cfg"].endswith(b"end 17\n"), "the plan of the default layout")

    data = json.loads(default.read_text(encoding="utf-8"))
    mine = dict(data, app_name="My car", removed=list(data.get("removed") or []) + ["battery"])
    mine["values"] = [v for v in data.get("values") or [] if v.get("builtin") != "battery" and v.get("metric") != "battery"]
    saved = Path(tmp) / "layout (1).json"
    saved.write_text(json.dumps(mine), encoding="utf-8-sig")
    layouts.apply(saved, payload)
    changed = snapshot(payload)
    ok(changed["plan.cfg"] != made["plan.cfg"] and b"\nend 16\n" in changed["plan.cfg"], "a removed value leaves the plan")
    ok(b'text="My car"' in changed["CarF10.xml"], "the chosen name is in the description")
    with ZipFile(payload / "CarF10_ALL_Texts.zip") as texts:
        ok("1=My car" in texts.read("en-US.txt").decode("utf-8"), "and in the texts")
    ok(layouts.CURRENT.read_text(encoding="utf-8")[0] == "{", "the layout is kept without a byte order mark")

    print("refusals: nothing changes")
    kept = layouts.CURRENT.read_bytes()
    too_many = dict(mine, values=[{"metric": "km_regen", "x": 10 * i, "y": 20, "digits": 6} for i in range(20)])
    for label, content in (("not JSON", "no"), ("some other JSON", '{"name": "x"}'), ("a list", "[1]"),
                           ("more images than iDrive draws", json.dumps(too_many)),
                           ("a value the page does not know",
                            json.dumps(dict(mine, values=[{"metric": "nonsense", "x": 1, "y": 1}, 5], order=7)))):
        bad = Path(tmp) / "bad.json"
        bad.write_text(content, encoding="utf-8")
        try:
            layouts.apply(bad, payload)
            refused = False
        except layouts.LayoutError:
            refused = True
        if label == "a value the page does not know":   # the editor's reader leaves such entries out
            ok(not refused, "an unknown value is left out, as in the editor")
            continue
        ok(refused and layouts.CURRENT.read_bytes() == kept and snapshot(payload) == changed, label)

    layouts.apply(default, payload)
    ok(snapshot(payload)["plan.cfg"] == made["plan.cfg"], "the original layout comes back")

print(f"\n{total} checks, {failed} failures")
sys.exit(bool(failed))
