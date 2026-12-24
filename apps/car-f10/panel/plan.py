# SPDX-License-Identifier: GPL-3.0-only
# The values of the car page as the editor describes them (the "values" of layout.json): what each one looks like
# (the same geometry as renderValue() in editor/editor.template.html), the pictures it needs and the table
# (plan.cfg, read by page/plan_file.hpp) the page code follows. A value is a row of digit cells (one image model each, from a set of 12 pictures
# per height and colour: 0-9, a minus and nothing), perhaps a pill behind it (one model), and texts (name, unit) that are
# drawn into the pill or, without a pill, into the picture of the car, so they cost no model.
import json
import math
from pathlib import Path

from PIL import Image, ImageDraw

from draw import font, WHITE, LIGHT, RED

HERE = Path(__file__).resolve().parent
GREEN = "#2ea043"
CAPTION = "#d5dae1"   # the texts of a value, unless the editor gives them a colour
TEXT_COLORS = {"white": WHITE, "blue": LIGHT, "grey": "#8f99a6", "red": RED, "yellow": "#ffb020", "green": GREEN}
CATALOG = {m["id"]: m for m in json.loads((HERE / "values.json").read_text(encoding="utf-8"))}

# the values the page knows (the enumerators are in page/plan_types.hpp); indices 0..17 stay fixed for existing plans
SHOWN = {"cabin_temp": "kCabin", "water_temp": "kWater", "oil_temp": "kOil", "gearbox_temp": "kGearbox", "gear": "kGear",
         "battery": "kBattery", "pre_dpf_temp": "kExhaust", "km_regen": "kKm", "diff_dpf": "kPressure", "soot": "kSoot",
         "tire_fl": "kTireP0", "tire_fr": "kTireP1", "tire_rl": "kTireP2", "tire_rr": "kTireP3",
         "tire_temp_fl": "kTireT0", "tire_temp_fr": "kTireT1", "tire_temp_rl": "kTireT2", "tire_temp_rr": "kTireT3",
         "ash": "kAsh", "rpm": "kRpm", "boost": "kBoost", "intake_temp": "kIntakeTemp", "charge_temp": "kChargeTemp",
         "rail": "kRail", "speed": "kSpeed", "torque": "kTorque", "turbo_cooldown": "kTurboCooldown",
         "air_flow": "kAirFlow", "pedal": "kPedal", "oil_pressure": "kOilPressure", "fuel_temp": "kFuelTemp",
         "tire_fl_psi": "kTireP0Psi", "tire_fr_psi": "kTireP1Psi", "tire_rl_psi": "kTireP2Psi", "tire_rr_psi": "kTireP3Psi",
         "km_regen_mi": "kKmMi", "speed_mph": "kSpeedMph", "boost_psi": "kBoostPsi", "oil_pressure_psi": "kOilPressurePsi"}
MAX_RULES, MAX_SETS = 4, 5
FIRST_IMAGE = 58000   # the pictures made here are numbered from this one


def js_round(value):
    return math.floor(value + 0.5)


def clamp(value, low, high):
    return min(max(value, low), high)


def number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool) and math.isfinite(value)


def percent(value, default, low):
    return clamp(js_round(value), low, 100) if number(value) else default


# ---- the old pills as values: the same presets as OLD / preset() in the editor
COLD_HOT = lambda cold, hot: [{"op": "<=", "val": cold, "color": "blue"}, {"op": ">=", "val": hot, "color": "red"}]
TYRE_RULE = [{"op": "<=", "val": 1.9, "color": "yellow"}]
OLD = {
    "tire0": {"metric": "tire_fl", "digits": 2, "height": 44, "rules": TYRE_RULE},
    "tire1": {"metric": "tire_fr", "digits": 2, "height": 44, "rules": TYRE_RULE},
    "tire2": {"metric": "tire_rl", "digits": 2, "height": 44, "rules": TYRE_RULE},
    "tire3": {"metric": "tire_rr", "digits": 2, "height": 44, "rules": TYRE_RULE},
    "cabin": {"metric": "cabin_temp", "height": 44, "prefix": "CABIN", "unit": "\u00b0C"},
    "water": {"metric": "water_temp", "height": 34, "prefix": "WATER", "unit": "\u00b0C", "rules": COLD_HOT(59, 105)},
    "oil": {"metric": "oil_temp", "height": 34, "prefix": "OIL", "unit": "\u00b0C", "rules": COLD_HOT(59, 130)},
    "gearbox": {"metric": "gearbox_temp", "height": 34, "prefix": "GEARBOX", "unit": "\u00b0C", "rules": COLD_HOT(49, 115)},
    "gear": {"metric": "gear", "digits": 1, "height": 34, "prefix": "GEAR"},
    "battery": {"metric": "battery", "height": 44, "prefix": "BATTERY", "unit": "%",
                "rules": [{"op": "<=", "val": 59, "color": "red"}, {"op": "<=", "val": 74, "color": "yellow"}]},
    "exhaust": {"metric": "pre_dpf_temp", "height": 44, "prefix": "EXHAUST", "unit": "\u00b0C"},
}


def preset(name):
    base = {"builtin": name, "compact": True, "digits": 3, "prefix": "", "unit": "", "rules": [], "color": "white",
            "pill": True, "opacity": 100, "bg_opacity": 84, "text_size": 0, "text_color": "default",
            "text_bold": False, "text_position": "above", "text_dx": 0, "text_dy": 0}
    base.update(json.loads(json.dumps(OLD[name])))
    return base


def clean_value(raw):
    """an entry of "values" read the way the editor reads it (addValue); None when it cannot be used"""
    if not isinstance(raw, dict):
        return None
    c = CATALOG.get(raw.get("metric"))
    if not c or not number(raw.get("x")) or not number(raw.get("y")):
        return None
    if c["id"] not in SHOWN:
        raise ValueError("the page cannot show %r yet (%s)" % (c["id"], c["label"]))
    text = lambda key, default: raw[key] if isinstance(raw.get(key), str) else default
    rules = []
    for r in raw.get("rules") if isinstance(raw.get("rules"), list) else []:
        if isinstance(r, dict) and r.get("op") in (">=", "<=") and number(r.get("val")) and r.get("color") in TEXT_COLORS:
            rules.append({"op": r["op"], "val": r["val"], "color": r["color"]})
    colour = raw.get("text_color")
    size = raw.get("text_size")
    split = raw.get("split") if isinstance(raw.get("split"), bool) else None
    sx = clamp(js_round(raw["split_x"]), 0, 690) if number(raw.get("split_x")) else None
    sy = clamp(js_round(raw["split_y"]), 0, 374) if number(raw.get("split_y")) else None
    return {
        "builtin": raw.get("builtin") if raw.get("builtin") in OLD else None, "compact": bool(raw.get("compact")),
        "metric": c["id"], "decimals": int(c["decimals"]), "x": js_round(raw["x"]), "y": js_round(raw["y"]),
        "cells": clamp(js_round(raw["digits"]) if number(raw.get("digits")) and raw["digits"] else c["digits"], 1, 6),
        "height": clamp(js_round(raw["height"]), 10, 90) if number(raw.get("height")) else 32,
        "pill": bool(raw.get("pill")), "prefix": text("prefix", ""), "unit": text("unit", c["unit"]),
        "color": raw["color"] if raw.get("color") in TEXT_COLORS else "white",
        "opacity": percent(raw.get("opacity"), 100, 10), "bg_opacity": percent(raw.get("bg_opacity"), 84, 0),
        "text_size": clamp(js_round(size), 8, 90) if number(size) and size >= 8 else 0,
        "text_color": colour if colour == "default" or colour in TEXT_COLORS else "default",
        "bold": bool(raw.get("text_bold")), "above": raw.get("text_position") == "above",
        "dx": clamp(js_round(raw["text_dx"]) if number(raw.get("text_dx")) else 0, -300, 300),
        "dy": clamp(js_round(raw["text_dy"]) if number(raw.get("text_dy")) else 0, -300, 300),
        "rules": rules[:3], "split": split, "split_x": sx, "split_y": sy,
    }


def rise(text, size, weight):
    """the visible height of a capital or a figure above its baseline"""
    return -font(size, weight).getbbox(text, anchor="ls")[1]


def geometry(v):
    """the size of a value and where its parts are, in pixels from its top left corner (renderValue in the editor)"""
    height = v["height"]
    cw, pw = js_round(height * 0.55), js_round(height * 0.23)
    small = v["compact"]
    pad_x = js_round(height * 0.32) if v["pill"] else 0
    pad_y = js_round(height * (0.23 if small else 0.22)) if v["pill"] else 0
    ps = v["text_size"] or (max(8, js_round(height * 0.32)) if small else max(11, js_round(height * 0.4)))
    us = v["text_size"] or (max(9, js_round(height * 0.41)) if small else max(12, js_round(height * 0.45)))
    gap = js_round(height * 0.18)
    weight = "Bold" if v["bold"] else "Medium"
    colour = CAPTION if v["text_color"] == "default" else TEXT_COLORS[v["text_color"]]
    above = v["above"] and v["prefix"]
    cap = 0 if not above else js_round(rise("E", ps, weight)) if small else js_round(ps * 1.05)
    cap_gap = js_round(height * (0.18 if small else 0.08)) if above else 0
    body = js_round(rise("0", height, "Bold")) if small else height
    base = pad_y + cap + cap_gap + body - (0 if small else max(2, js_round(height * 4 / 44)))
    wp = math.ceil(font(ps, weight).getlength(v["prefix"])) if v["prefix"] else 0
    wu = math.ceil(font(us, weight).getlength(v["unit"])) if v["unit"] else 0
    n, dec = v["cells"], v["decimals"]
    row = (wp + gap if wp and not above else 0) + n * cw + (pw if dec > 0 else 0) + (gap + wu if wu else 0)
    content = max(row, wp) if above else row
    x = pad_x + ((content - row) // 2 if small else 0)
    texts = []
    if wp and not above:
        texts.append((v["prefix"], ps, weight, colour, x + v["dx"], base + v["dy"]))
        x += wp + gap
    cells = [x + i * cw + (pw if dec > 0 and i >= n - dec else 0) for i in range(n)]
    x += n * cw + (pw if dec > 0 else 0)
    if wu:
        x += gap
        texts.append((v["unit"], us, weight, colour, x, base))
    if above:
        texts.append((v["prefix"], ps, weight, colour, pad_x + ((content - wp) // 2 if small else 0) + v["dx"],
                      pad_y + cap + v["dy"]))
    return {"size": (pad_x * 2 + content, pad_y * 2 + cap + cap_gap + body), "base": base, "cw": cw, "pw": pw,
            "cells": cells, "texts": texts, "rise": math.ceil(rise("0", height, "Bold"))}


def fade(image, percent_):
    if percent_ < 100:
        image.putalpha(image.getchannel("A").point(lambda a: round(a * percent_ / 100)))
    return image


def glyph_set(height, colour, opacity, point=False, gear=False):
    """twelve pictures: 0 to 9, a minus and nothing (plus P, R, N, D for gear sets). With point the picture is wider by
    the room of a decimal point, which is drawn at its left (the first figure after the point carries it)"""
    cw, pw = js_round(height * 0.55), js_round(height * 0.23)
    top = math.ceil(rise("0", height, "Bold"))
    face = font(height, "Bold")
    left = pw if point else 0
    out = []
    alphabet = "0123456789\u2212 PRND" if gear and not point else "0123456789\u2212 "
    for char in alphabet:
        image = Image.new("RGBA", (cw + left, top + 1))
        draw = ImageDraw.Draw(image)
        if char != " ":
            draw.text((left + cw / 2, top), char, TEXT_COLORS[colour], font=face, anchor="ms")
        if point:
            draw.text((pw / 2, top), ".", TEXT_COLORS[colour], font=face, anchor="ms")
        out.append(fade(image, opacity))
    return out


def draw_texts(image, texts, origin=(0, 0), opacity=100):
    """the texts of a value drawn on a picture, from the corner origin"""
    layer = Image.new("RGBA", image.size)
    for text, size, weight, colour, x, base in texts:
        ImageDraw.Draw(layer).text((x + origin[0], base + origin[1]), text, colour, font=font(size, weight), anchor="ls")
    image.alpha_composite(fade(layer, opacity))


def pill_image(v, geo):
    width, height = geo["size"]
    image = Image.new("RGBA", (width * 4, height * 4))
    ImageDraw.Draw(image).rounded_rectangle((0, 0, width * 4 - 1, height * 4 - 1), radius=height * 2,
                                            fill=(7, 9, 12, js_round(255 * v["bg_opacity"] / 100)))
    image = image.resize((width, height), Image.Resampling.LANCZOS)
    draw_texts(image, geo["texts"])
    return fade(image, v["opacity"])


def limit(rule, decimals):
    """a rule of the editor (against the value as it is written) as a whole number of the smallest unit"""
    scaled = rule["val"] * 10 ** decimals
    return math.floor(scaled + 1e-9) if rule["op"] == "<=" else math.ceil(scaled - 1e-9)


class Pictures:
    """the pictures of the values: glyph sets shared by every value of the same height, colour and opacity"""

    def __init__(self):
        self.images, self.sets, self.next = {}, {}, FIRST_IMAGE

    def add(self, pictures):
        base = self.next
        for i, picture in enumerate(pictures):
            self.images[base + i] = picture
        self.next += len(pictures)
        return base

    def glyphs(self, v, colour, point):
        gear = v["metric"] == "gear" and not point
        key = (v["height"], colour, v["opacity"], point, gear)
        if key not in self.sets:
            self.sets[key] = self.add(glyph_set(v["height"], colour, v["opacity"], point, gear))
        return self.sets[key]


def plan_value(v, geo, pictures, models, pill_model):
    """the row of the table of one value; models gives the model numbers (the pill and then the cells)"""
    colours = [v["color"]]
    for rule in v["rules"]:
        if rule["color"] not in colours:
            colours.append(rule["color"])
    if len(colours) > MAX_SETS or len(v["rules"]) > MAX_RULES:
        raise ValueError("too many colours in the rules of %s" % v["metric"])
    n, dec = v["cells"], v["decimals"]
    point = n - dec if dec > 0 and n > dec else -1
    sets = [pictures.glyphs(v, c, False) for c in colours]
    psets = [pictures.glyphs(v, c, True) for c in colours] if point >= 0 else [0] * len(colours)
    pill = pictures.add([pill_image(v, geo)]) if v["pill"] else 0
    return {"shown": SHOWN[v["metric"]], "cells": n, "decimals": dec, "point": point,
            "pill_model": pill_model, "pill_image": pill, "first_cell": models,
            "sets": sets, "psets": psets,
            "rules": [(rule["op"] == "<=", limit(rule, dec), colours.index(rule["color"])) for rule in v["rules"]]}


def text(plan):
    """plan.cfg, the table the page reads (page/plan_file.hpp)"""
    lines = ["F10PLAN 1", "models %d" % plan["models"]]
    for name in ("ring", "arms", "lights_front", "lights_rear", "dpf_pill", "dpf_dot", "soot", "doors"):
        lines.append("%s %d" % (name, plan["fixed"].get(name, 0)))   # 0: not on the page
    for v in plan["values"]:
        sets = (v["sets"] + [0] * MAX_SETS)[:MAX_SETS]
        psets = (v["psets"] + [0] * MAX_SETS)[:MAX_SETS]
        rules = (v["rules"] + [(False, 0, 0)] * MAX_RULES)[:MAX_RULES]
        row = [ORDER.index(v["shown"]), v["cells"], v["decimals"], v["point"], v["pill_model"], v["pill_image"],
               v["first_cell"], *sets, *psets, len(v["rules"]), *(int(x) for rule in rules for x in rule)]
        lines.append("value " + " ".join(map(str, row)))
    lines.append("end %d" % len(plan["values"]))
    return "\n".join(lines) + "\n"


ORDER = list(SHOWN.values())   # the numbers of the enumerators of Shown in page/plan_types.hpp
