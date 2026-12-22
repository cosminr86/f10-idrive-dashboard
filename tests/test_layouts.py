# SPDX-License-Identifier: GPL-3.0-only
"""The layout tools as a release package has them: only the files that go into the zip are copied to a temporary folder,
and there the editor is made and saved layouts are put into a (stand-in) built app. No QNX and no BMW files.

usage: python tests/test_layouts.py
"""
import base64
import importlib.util
import io
import json
import shutil
import sys
import tempfile
from pathlib import Path
from zipfile import ZipFile

from PIL import Image, ImageDraw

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


def entries(folder):
    """the pictures themselves: the archive also holds the time it was written"""
    with ZipFile(folder / "CarF10_ALL_Images.zip") as pictures:
        return {name: pictures.read(name) for name in pictures.namelist()}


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
    original = entries(payload)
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

    print("another car")
    def url(image, kind="PNG"):
        buffer = io.BytesIO()
        image.save(buffer, kind)
        return f"data:image/{kind.lower()};base64," + base64.b64encode(buffer.getvalue()).decode()

    def drawing(*boxes, color="white"):
        image = Image.new("RGBA", (1344, 756))
        for box in boxes:
            ImageDraw.Draw(image).rounded_rectangle(box, 40, outline=color, width=6)
        return image

    body = (30, 100, 1315, 640)
    car = {"version": 1, "name": "test", "box": list(body), "off": url(drawing(body), "WEBP"),
           "lit": url(drawing(body, (31, 160, 110, 240), (1250, 500, 1314, 580))),
           "doors": [url(drawing((400, 560, 700, 750), color="red")), None, None,
                     url(drawing((750, 2, 1000, 170), color="red"))],
           "tyres": [[240, 580], [240, 170], [1060, 580], [1060, 170]], "cabin": [700, 370], "edit": {"ignored": True}}
    other = Path(tmp) / "car.json"
    other.write_text(json.dumps(dict(mine, car=car)), encoding="utf-8")
    layouts.apply(saved, payload)
    layouts.apply(other, payload)
    with_car = snapshot(payload)
    ok(with_car["plan.cfg"] == changed["plan.cfg"], "another car takes the same places on the page")
    with ZipFile(payload / "CarF10_ALL_Images.zip") as pictures:
        shut, opened = pictures.read("56300.png"), pictures.read("56301.png")
    ok(with_car["CarF10_ALL_Images.zip"] != changed["CarF10_ALL_Images.zip"] and shut != opened,
       "with its own pictures and an open door")
    ok(len(with_car["CarF10_ALL_Images.zip"]) < 1_024_000, "under the size iDrive loads")
    ok(layouts.open_editor().is_file(), "the editor opens with that car")
    kept = layouts.CURRENT.read_bytes()
    for label, wrong in (("a picture of another size", dict(car, off=url(Image.new("RGBA", (100, 50))))),
                         ("not a PNG or WebP", dict(car, lit="data:image/svg+xml;base64,PHN2Zy8+")),
                         ("a broken picture", dict(car, lit="data:image/png;base64,AAAA")),
                         ("wheels missing", dict(car, tyres=[[1, 2]])),
                         ("a car standing upright", dict(car, box=[500, 10, 800, 740])),
                         ("an unknown version", dict(car, version=2))):
        bad = Path(tmp) / "bad.json"
        bad.write_text(json.dumps(dict(mine, car=wrong)), encoding="utf-8")
        try:
            layouts.apply(bad, payload)
            refused = False
        except layouts.LayoutError:
            refused = True
        ok(refused and layouts.CURRENT.read_bytes() == kept and snapshot(payload) == with_car, label)

    layouts.apply(default, payload)
    ok(snapshot(payload)["plan.cfg"] == made["plan.cfg"], "the original layout comes back")
    ok(entries(payload) == original, "and the F10 with it")

print(f"\n{total} checks, {failed} failures")
sys.exit(bool(failed))
