# SPDX-License-Identifier: GPL-3.0-only
# Builds EDITOR.html: an editor in which you drag the values of the dashboard where you want them on the car.
# usage: python -B editor/editor.py   (or double-click editor/EDITOR.cmd)
# The editor uses the same pictures as the app. Its result ("Save") is layout.json, which layout.py reads.
import base64, io, json, sys, tempfile
from pathlib import Path
from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.dont_write_bytecode = True
for p in ("tools/build", "platform/sport-page/panel", "apps/car-f10/panel"):
    sys.path.insert(0, str(ROOT / p))
import layout as L
import plan

OUT = HERE / "EDITOR.html"
FONTS = ROOT / "platform/sport-page/panel/fonts"
PAGE_IMAGES = 60   # what iDrive draws of a page
LABELS = {"ring": "G circle", "tire0": "Front left wheel", "tire1": "Front right wheel", "tire2": "Rear left wheel",
          "tire3": "Rear right wheel", "cabin": "Cabin", "water": "Water", "oil": "Engine oil", "gearbox": "Gearbox oil",
          "gear": "Gear", "battery": "Battery", "exhaust": "Exhaust", "dpf": "DPF (soot)"}


# images each element of the page costs (the pill and one per figure, the G circle with its four arms)
COST = {"ring": 5, "tire0": 4, "tire1": 4, "tire2": 4, "tire3": 4, "cabin": 5, "water": 4, "oil": 4, "gearbox": 4, "gear": 1,
        "battery": 4, "exhaust": 4, "dpf": 5}
CATALOG = Path(L.__file__).with_name("values.json")   # the values that can be placed besides the fixed ones


def png(image):
    buffer = io.BytesIO()
    image.save(buffer, "PNG")
    return "data:image/png;base64," + base64.b64encode(buffer.getvalue()).decode()


def sample(pill, parts):
    picture = pill.copy()
    for glyph, at in parts:
        picture.alpha_composite(glyph, (round(at[0]), round(at[1])))
    return picture


def webp(image):
    buffer = io.BytesIO()
    image.save(buffer, "WEBP", quality=90)
    return "data:image/webp;base64," + base64.b64encode(buffer.getvalue()).decode()


def built_in_car(rhd=False):
    """the F10 in the form the editor keeps any car in, to show its doors and lights behind the values"""
    car = L.F10_RHD if rhd else L.F10
    areas = L.DOOR_AREA_RHD if rhd else L.DOOR_AREA
    doors = [L.door_layer(L.DOOR_FILES[k][side], areas[side], rhd=rhd) for k in ("front", "rear") for side in (0, 1)]
    return {"box": list(car.box), "off": webp(car.source), "lit": webp(car.lit),
            "doors": [webp(d) for d in doors], "tyres": [list(p) for p in car.tyres], "cabin": list(car.cabin),
            "left": L.CAR_LEFT_RHD if rhd else L.CAR_LEFT}


def pictures():
    """each item as it looks in the app with a sample value"""
    big, small, soot = (list(L.digits(L.WHITE, kind)) for kind in ("normal", "small", "soot"))
    point = next(L.points())
    out = {}
    g = L.tire_geometry()
    left, top = g["digits"]
    parts = ((big[2], (left, top)), (point, (left + L.GW, top)), (big[4], (left + L.GW + L.PW, top)))
    for i in range(4):
        out["tire%d" % i] = sample(L.tire_pill(), parts)
    g = L.cabin_geometry()
    left, top = g["digits"]
    out["cabin"] = sample(L.cabin_pill(), ((big[2], (left, top)), (big[1], (left + L.GW, top)),
                                          (point, (left + 2*L.GW, top)), (big[5], (left + 2*L.GW + L.PW, top))))

    def small_value(pill, tiny, text):
        g = L.small_geometry(tiny)
        glyphs = small if tiny else big
        left, top = g["digits"]
        parts = []
        for i, char in enumerate(reversed(text.rjust(3))):   # the least significant figure is the rightmost
            glyph = glyphs[11 if char == " " else int(char)]
            parts.append((glyph, (left + (2 - i) * g["cell"][0], top)))
        return sample(pill, parts)
    out["water"] = small_value(L.small_pill("WATER", "°C", True), True, "90")
    out["oil"] = small_value(L.small_pill("OIL", "°C", True), True, "95")
    out["gearbox"] = small_value(L.small_pill("GEARBOX", "°C", True), True, "48")
    out["battery"] = small_value(L.small_pill("BATTERY", "%"), False, "85")
    out["exhaust"] = small_value(L.small_pill("EXHAUST", "°C"), False, "250")
    out["gear"] = list(L.gear_images())[6]
    g = L.dpf_geometry()
    base = L.dpf_pill()
    base.alpha_composite(list(L.dpf_icons())[2], g["icon"])
    left, top = g["digits"]
    out["dpf"] = sample(base, ((soot[0], (left + 2*g["cell"][0], top)), (soot[4], (left + g["cell"][0], top))))
    out["ring"] = L.ring()
    return out


def main():
    panel = L.Panel(positions={})
    with tempfile.TemporaryDirectory() as tmp:
        panel.generate(Path(tmp) / "p.xml")
        right = L.Panel(positions={}, texts=[], drive="rhd")
        right.generate(Path(tmp) / "r.xml")
    full, _ = L.backdrop(L.FULL[0], L.FULL[1], L.CAR_LEFT)
    black = Image.new("RGBA", full.size, (7, 9, 12, 255))
    black.alpha_composite(full)
    images = pictures()
    saved = L.saved_positions()
    items = []
    for name in L.PLACEABLE:
        x, y, w, h = panel.slots[name]
        assert images[name].size == (w, h), (name, images[name].size, (w, h))
        sx, sy = saved.get(name, (x, y))
        items.append({"name": name, "label": LABELS[name], "w": w, "h": h, "dx": x, "dy": y, "x": sx, "y": sy,
                      "rx": right.slots[name][0], "ry": right.slots[name][1],
                      "img": png(images[name])})
    for item in items:
        item["cost"] = COST[item["name"]]
    values = json.loads(CATALOG.read_text(encoding="utf-8"))
    for value in values:   # the editor can place any of them, the app draws only the ones plan.py knows
        if value["id"] not in plan.SHOWN:
            value["label"] += " (not in the app yet)"
    try:
        raw = json.loads(L.POSITIONS.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        raw = {}
    initial = raw if isinstance(raw, dict) else {}   # layout.json as it is; the page checks every field itself
    font = lambda weight: "data:font/ttf;base64," + base64.b64encode((FONTS / f"SairaCondensed-{weight}.ttf").read_bytes()).decode()
    ascent, descent = L.font(100).getmetrics()
    html = (HERE / "editor.template.html").read_text(encoding="utf-8")
    car = (HERE / "car.js").read_text(encoding="utf-8")
    car = (car.replace("__CARVIEW__", json.dumps({"scale": L.FULL[1], "left": L.CAR_LEFT, "splitScale": L.SPLIT[1],
                                                  "splitWidth": L.SPLIT[0], "tireOut": list(L.TIRE_OUT), "mirror": L.MIRROR}))
              .replace("__F10CAR__", json.dumps(built_in_car(False)))
              .replace("__F10CAR_RHD__", json.dumps(built_in_car(True))))
    for key, value in (("__CAR_JS__", car), ("__BACKDROP__", png(black.convert("RGB"))), ("__ITEMS__", json.dumps(items)),
                       ("__VALUES__", json.dumps(values)), ("__INITIAL__", json.dumps(initial)),
                       ("__COLORS__", json.dumps(L.TEXT_COLORS)),
                       ("__FONT_MEDIUM__", font("Medium")), ("__FONT_BOLD__", font("Bold")),
                       ("__ASCENT__", str(ascent / 100)), ("__DESCENT__", str(descent / 100)),
                       ("__BUDGET__", str(PAGE_IMAGES))):
        html = html.replace(key, value.replace("<", "\\u003c") if key in ("__ITEMS__", "__VALUES__", "__INITIAL__") else value)
    OUT.write_text(html, encoding="utf-8", newline="\n")
    print("wrote", OUT, "with", len(items), "elements")


main()
