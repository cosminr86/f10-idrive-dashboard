# SPDX-License-Identifier: GPL-3.0-only
# the F10 wireframe on the left with tyre pressures, interior temperature and lights, and in a column at its right
# the G circle, water, oil, gearbox, exhaust, DPF and battery
from pathlib import Path
import json
import math
import re

from PIL import Image, ImageChops, ImageDraw, ImageFilter

import cars
from draw import font, label, WHITE, LIGHT, RED, OFF
from sport_panel import Panel as SportPanel

HERE = Path(__file__).resolve().parent
import plan
from plan import GREEN, CAPTION, TEXT_COLORS   # CAPTION: the small texts on the pills and the circle, nearly white
GW, GH = 24, 44            # one digit cell
PW = 10                    # the decimal point
SEGMENTS = 14
CAR_SOURCE = HERE / "car.png"                # the car with its lights off
CAR_LIT = HERE / "car-lights-on.png"          # the same picture with the head and tail lights on
# the installed image numbers are the ones in page/models.hpp (the models and the pictures of the values are numbered by plan.py)
HEADER = (HERE.parent / "page/models.hpp").read_text()


def number(name):
    return int(re.search(r"\b%s = (\d+)" % name, HEADER).group(1))


def box_of(picture):
    return picture.point(lambda v: 255 if v > 60 else 0).getbbox()

SOURCE = Image.open(CAR_SOURCE).convert("RGBA")           # light lines on a transparent ground
BOX = SOURCE.getchannel("A").point(lambda v: 255 if v > 128 else 0).getbbox()


def on_black(picture):
    ground = Image.new("RGBA", picture.size, (0, 0, 0, 255))
    ground.alpha_composite(picture)
    return ground.convert("RGB")


# where the user put the values with editor/EDITOR.html: the top left corner of each in the full layout
# (the split screen layout stays automatic). Without the file everything is where the constants below put it.
POSITIONS = HERE / "layout.json"
PLACEABLE = ("ring", "tire0", "tire1", "tire2", "tire3", "cabin", "water", "oil", "gearbox", "gear", "battery", "exhaust",
             "dpf")


def saved_positions(path=POSITIONS):
    try:
        data = json.loads(Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}
    spots = {}
    for name in PLACEABLE:
        spot = data.get(name) if isinstance(data, dict) else None
        if isinstance(spot, dict) and all(isinstance(spot.get(k), (int, float)) and not isinstance(spot.get(k), bool)
                                          for k in "xy"):
            spots[name] = (round(spot["x"]), round(spot["y"]))
    return spots


# free texts the user added in the editor: drawn into the picture of the car, so they cost no image of the page.
# x is the left edge and y the baseline, in page pixels of the full layout


def saved_texts(path=POSITIONS):
    try:
        data = json.loads(Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return []
    texts = []
    for item in (data.get("texts") if isinstance(data, dict) else None) or []:
        if not isinstance(item, dict) or not isinstance(item.get("text"), str) or not 0 < len(item["text"]) <= 40:
            continue
        numbers = [item.get(k) for k in ("x", "y", "size")]
        if not all(isinstance(v, (int, float)) and not isinstance(v, bool) for v in numbers):
            continue
        if not 8 <= numbers[2] <= 90 or item.get("color", "white") not in TEXT_COLORS:
            continue
        opacity = item.get("opacity", 100)
        if not isinstance(opacity, (int, float)) or isinstance(opacity, bool) or not 10 <= opacity <= 100:
            opacity = 100
        angle = item.get("angle", 0)
        if not isinstance(angle, (int, float)) or isinstance(angle, bool) or not -180 <= angle <= 180:
            angle = 0
        sx = item.get("split_x")
        sy = item.get("split_y")
        has_sxy = all(isinstance(v, (int, float)) and not isinstance(v, bool) for v in (sx, sy))
        texts.append({"text": item["text"], "x": round(numbers[0]), "y": round(numbers[1]), "size": round(numbers[2]),
                      "color": item.get("color", "white"), "bold": bool(item.get("bold")), "opacity": round(opacity),
                      "angle": round(angle), "split": bool(item.get("split")),
                      "split_x": round(sx) if has_sxy else None, "split_y": round(sy) if has_sxy else None})
    return texts


# the name of the app in the menu and in its title bar ("app_name" in layout.json); letters, digits, a few signs, at most 24
APP_NAME = "Dashboard"


def app_name(path=POSITIONS):
    try:
        data = json.loads(Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return APP_NAME
    name = data.get("app_name") if isinstance(data, dict) else None
    if isinstance(name, str) and 1 <= len(name.strip()) <= 24 and re.fullmatch(r"[\w .\-&()+]+", name.strip()):
        return name.strip()
    return APP_NAME


def draw_texts(picture, texts, offset=(0, 0)):
    for item in texts:
        layer = Image.new("RGBA", picture.size)   # drawn apart and laid over, so a see-through text blends with the car
        face = font(item["size"], "Bold" if item["bold"] else "Medium")
        x, y = item["x"] - offset[0], item["y"] - offset[1]
        ImageDraw.Draw(layer).text((x, y), item["text"], TEXT_COLORS[item["color"]], font=face, anchor="ls")
        if item["angle"]:   # turned around the middle of its line box, the same point the editor turns it around
            above, below = font(100).getmetrics()
            box = (above + below) * item["size"] / 100
            layer = layer.rotate(-item["angle"], Image.Resampling.BICUBIC,
                                 center=(x + face.getlength(item["text"]) / 2, y - above * item["size"] / 100 + box / 2))
        if item["opacity"] < 100:
            layer.putalpha(layer.getchannel("A").point(lambda v: round(v * item["opacity"] / 100)))
        picture.alpha_composite(layer)


# points in pixels of the car picture; the front points left and the driver's side is at the bottom
TYRES = [(233, 592), (250, 188), (1045, 608), (1078, 190)]      # FL, FR, RL, RR
CABIN = (715, 346)   # the split screen: the middle of the car
HOOD = (205, 333)   # the middle of the bonnet, on the centre line of the car (the BMW roundel is at y 333)

TIRE_OUT = (24, -36)   # how far the pressure of a wheel on the driver's side (down) and the other side (up) is moved outward, in page pixels

# width of the layout and the size of the car in it. The full layout shows the car as large as it can be with the open
# doors whole: they reach 71 picture pixels above and 82 below the car, so 0.49 (639 x 293 px) is the most the 374 px of
# the page allow. FULL_OLD and OLD_LEFT are the size and place before, which the default places of the values were made for.
FULL, SPLIT = (1024, 0.49), (690, 0.498)
FULL_OLD, OLD_LEFT = 0.468, 8
CAR_LEFT = 154                               # in the full layout the car and the values are centred on the screen (the page starts 95 px right of the left edge of the 1280 px screen, so its middle is at page x 545)

# the values on the car and the G circle at the right of it (full layout only): centres in page pixels
ROW_Y = 170                                   # water, oil, gearbox, interior and battery share this line
MID_Y = 187                                   # the middle line of the car on the page


def follow(point):
    """a place made for the old size of the car, moved to the same place on the bigger car"""
    k = FULL[1] / FULL_OLD
    return round(CAR_LEFT + (point[0] - OLD_LEFT) * k), round(MID_Y + (point[1] - MID_Y) * k)


WATER_AT, OIL_AT, GEARBOX_AT = follow((62, ROW_Y)), follow((150, ROW_Y)), follow((238, ROW_Y))
CABIN_AT = follow((368, ROW_Y))
BATTERY_AT = follow((548, ROW_Y))
EXHAUST_AT = follow((588, 282))               # next to the tail light on the driver's side
GEAR_AT = follow((238, 243))                  # under the gearbox temperature
DPF_AT = follow((385, 252))
RING_AT = (934, 86)                           # the G circle, in the free space at the right of the car

# the lights are cut out of the lit picture: the area at the nose and the one at the tail, in picture pixels
LIGHTS_FRONT = (0, 110, 200, 600)
LIGHTS_REAR = (1180, 110, 1344, 600)


CAR_MASK, LIGHTS_MASK = 0xFF, 0xFF   # the car and the lights keep every shade


def lean(image, mask=0xF8):
    """fewer shades and no faint noise: the pictures of a colour car would not fit in the 900 kB of images"""
    r, g, b, a = image.split()
    a = a.point(lambda v: 0 if v < 10 else v & mask)
    low = lambda v: v & mask
    return Image.merge("RGBA", (r.point(low), g.point(low), b.point(low), a))


def car_picture(scale, car=None):
    wire = (car or F10).wire
    return wire.resize((int(wire.size[0] * scale), int(wire.size[1] * scale)), Image.Resampling.LANCZOS)


EXTRA = 110   # how far the beams and the glow are carried on past the edge of the picture, in picture pixels


def lights(area, scale, leftwards, cut=0, car=None):
    """what the lit picture adds to the dark one inside an area: light on a transparent ground. The beams (and the
    tail glow) are cut off at the edge of the picture, so they are carried on, fading, beyond it"""
    car = car or F10
    off, lit = on_black(car.source).crop(area), on_black(car.lit).crop(area)
    extra = ImageChops.subtract(lit, off).point(lambda v: max(0, (v - 14) * 255 // 241))
    width, height = extra.size
    wide = Image.new("RGB", (width + EXTRA, height))
    wide.paste(extra, (EXTRA if leftwards else 0, 0))
    edge = 0 if leftwards else width - 1              # the column of the picture that touches its border
    column = [extra.getpixel((edge, y)) for y in range(height)]
    for d in range(1, EXTRA + 1):
        fade = math.exp(-d / 48.0)
        x = EXTRA - d if leftwards else width - 1 + d
        for y in range(height):
            wide.putpixel((x, y), tuple(int(c * fade) for c in column[y]))
    wide = wide.filter(ImageFilter.GaussianBlur(1.2))
    r, g, b = wide.split()
    alpha = ImageChops.lighter(ImageChops.lighter(r, g), b)
    out = Image.new("RGBA", wide.size)
    px, ap, src = out.load(), alpha.load(), wide.load()
    for y in range(height):
        for x in range(wide.size[0]):
            a = ap[x, y]
            if a >= 2:
                red, green, blue = src[x, y]
                m = max(red, green, blue)
                px[x, y] = (red*255//m, green*255//m, blue*255//m, min(255, int(a * 1.3)))
    picture = out.resize((round(out.size[0]*scale), round(out.size[1]*scale)), Image.Resampling.LANCZOS)
    return lean(picture.crop((cut, 0, picture.size[0], picture.size[1])), LIGHTS_MASK)


# the open doors: a picture of the whole car for each door, in the frame of the car picture. Each is reduced to what
# it changes: the lines of the open door, and a patch in the colour of the page over the lines of the closed door that
# are gone. The pictures of both doors of a side share one area, so a side is one model with four pictures.
DOOR_FILES = {"front": ("car-door-driver.png", "car-door-passenger.png"),            # driver's side, passenger's side
              "rear": ("car-door-rear-left.png", "car-door-rear-right.png")}
DOOR_AREA = ((400, 410, 1060, 750), (420, 0, 1060, 235))    # in the pixels of the pictures: driver's side, other side
DOOR_GROUND = (7, 9, 12)
DOOR_MASK = 0xF0   # coarser shades than the car: the open doors are a few lines on a dark ground


# The right-hand-drive F10. The pictures are not exactly from above: the near side of the car, with the faces of its
# wheels, is at the bottom. Turned upside down the car would hang from the ceiling, so it is mirrored left to right: it
# stands on its wheels, the driver sits on the right, and the nose points to the right.
CAR_W = SOURCE.size[0]
ROUNDEL = (77, 333, 18)   # the badge on the bonnet, centre and radius: it must not be mirrored


def mirror_box(box):
    return CAR_W - box[2], box[1], CAR_W - box[0], box[3]


def mirror_car(image):
    out = image.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    x, y, r = ROUNDEL
    disc = Image.new("L", (2 * r, 2 * r))
    ImageDraw.Draw(disc).ellipse((0, 0, 2 * r - 1, 2 * r - 1), fill=255)
    out.paste(image.crop((x - r, y - r, x + r, y + r)), (CAR_W - x - r, y - r), disc)
    return out


SOURCE_RHD = mirror_car(SOURCE)
LIT_LHD = Image.open(CAR_LIT).convert("RGBA")
LIT_RHD = mirror_car(LIT_LHD)
BOX_RHD = mirror_box(BOX)
DOOR_AREA_RHD = (mirror_box(DOOR_AREA[0]), mirror_box(DOOR_AREA[1]))
TYRES_RHD = [(CAR_W - TYRES[i][0], TYRES[i][1]) for i in (1, 0, 3, 2)]   # the left wheels are now at the top
CABIN_RHD = (CAR_W - CABIN[0], CABIN[1])
MIRROR = 2 * 545   # the middle of the screen in page pixels, twice: x becomes MIRROR - x - width
CAR_LEFT_RHD = MIRROR - CAR_LEFT - int((BOX[2] - BOX[0]) * FULL[1])


def luminance(picture):
    return on_black(picture).convert("L")


def door_layer(path, area, rhd=False):
    """what the picture with this door open changes in the car picture, as a layer the size of the picture"""
    door = Image.open(HERE / path).convert("RGBA")
    if rhd:
        door = mirror_car(door)
    shut, open_ = luminance(SOURCE_RHD if rhd else SOURCE), luminance(door)
    gone = ImageChops.subtract(shut, open_).point(lambda v: 0 if v < 40 else 255)
    new = ImageChops.subtract(open_, shut).point(lambda v: 0 if v < 40 else 255)
    near = ImageChops.lighter(gone, new)
    box = Image.new("L", door.size)
    box.paste(255, area)
    near = ImageChops.multiply(near.filter(ImageFilter.MaxFilter(15)), box).filter(ImageFilter.GaussianBlur(2))
    layer = Image.new("RGBA", door.size, DOOR_GROUND + (0,))
    layer.putalpha(ImageChops.multiply(gone.filter(ImageFilter.MaxFilter(3)), box).point(lambda v: v * 9 // 10))
    lines = door.copy()
    lines.putalpha(ImageChops.multiply(door.getchannel("A"), near))
    layer.alpha_composite(lines)
    return layer


def f10_doors(side):
    """the front and the rear door of a side of the F10, and the area of the picture they stay in"""
    area = DOOR_AREA[side]
    return [door_layer(DOOR_FILES[k][side], area) for k in ("front", "rear")], area


def f10_doors_rhd(side):
    """the same for the right-hand-drive F10"""
    area = DOOR_AREA_RHD[side]
    return [door_layer(DOOR_FILES[k][side], area, rhd=True) for k in ("front", "rear")], area


def door_pictures(side, scale, car=None):
    """the four pictures of one side at the scale of a layout: none, front door, rear door, both; and where the
    area starts in the pixels of the car picture"""
    car = car or F10
    layers, area = car.doors(side)
    both = layers[0].copy()
    both.alpha_composite(layers[1])
    small = car_picture(scale, car)
    fx, fy = small.size[0] / car.wire.size[0], small.size[1] / car.wire.size[1]
    size = (max(1, round((area[2] - area[0]) * fx)), max(1, round((area[3] - area[1]) * fy)))
    pictures = [Image.new("RGBA", size)]
    for layer in (layers[0], layers[1], both):
        pictures.append(lean(layer.crop(area).resize(size, Image.Resampling.LANCZOS), DOOR_MASK))
    return pictures, (area[0], area[1])


def backdrop(width, scale, left=None, car=None):
    image = Image.new("RGBA", (width, 374))
    picture = car_picture(scale, car)
    ox, oy = (width - picture.size[0]) // 2 if left is None else left, (374 - picture.size[1]) // 2
    image.alpha_composite(picture, (ox, oy))
    return lean(image, CAR_MASK), (ox, oy)


def to_page(point, scale, offset, car=None):
    box = (car or F10).box
    return offset[0] + (point[0] - box[0]) * scale, offset[1] + (point[1] - box[1]) * scale


# the car the project comes with (LHD and UK RHD); another one can come with the layout (cars.py)
F10 = cars.Car(SOURCE, LIT_LHD, BOX, TYRES, CABIN, LIGHTS_FRONT, LIGHTS_REAR, f10_doors)
F10_RHD = cars.Car(SOURCE_RHD, LIT_RHD, BOX_RHD, TYRES_RHD, CABIN_RHD,
                   mirror_box(LIGHTS_FRONT), mirror_box(LIGHTS_REAR), f10_doors_rhd)


def pill(size, draw_text=None):
    image = Image.new("RGBA", (size[0]*4, size[1]*4))
    ImageDraw.Draw(image).rounded_rectangle((0, 0, size[0]*4-1, size[1]*4-1), radius=size[1]*2, fill=(7, 9, 12, 215))
    image = image.resize(size, Image.Resampling.LANCZOS)
    if draw_text:
        draw_text(ImageDraw.Draw(image), image)
    return image


def _measure(height):
    box = font(height, "Bold").getbbox("0", anchor="ls")           # relative to the baseline
    return -box[1]                                                   # height of a digit above its baseline


# the figures come in three sizes: normal (24x44), small (19x34: water, oil, gearbox) and soot (13x24: on the filter)
SIZES = {"normal": (GW, GH), "small": (19, 34), "soot": (13, 24)}
DIGIT_H = _measure(GH)          # the visible height of a digit
CELL_TOP = GH - 4 - DIGIT_H     # where the digit starts inside its 24x44 cell
PAD_X, PAD_Y, GAP = 14, 10, 8   # space around the text of a pill, between a number and its unit
DPF_ICON = (128, 42)


def baseline(size):
    return size[1] - max(2, round(size[1] * 4 / 44))


def cell_top(size):
    return baseline(size) - _measure(size[1])


def text_width(text, size):
    return font(size).getbbox(text, anchor="ls")[2]


def text_height(text, size):
    return -font(size).getbbox(text, anchor="ls")[1]


def tire_geometry():
    size = (PAD_X*2 + 2*GW + PW, PAD_Y*2 + DIGIT_H)
    return {"size": size, "digits": (PAD_X, PAD_Y - CELL_TOP)}


def tire_pill():
    return pill(tire_geometry()["size"])


def cabin_geometry():
    row = 3*GW + PW + GAP + text_width("°C", 20)
    caption = text_width("CABIN", 14)
    content = max(row, caption)
    head = text_height("CABIN", 14)
    size = (PAD_X*2 + content, PAD_Y*2 + head + GAP + DIGIT_H)
    left = PAD_X + (content - row) // 2
    base = PAD_Y + head + GAP + DIGIT_H
    return {"size": size, "digits": (left, base - DIGIT_H - CELL_TOP), "baseline": base,
            "unit_x": left + 3*GW + PW + GAP, "caption_y": PAD_Y + head}


def cabin_pill():
    g = cabin_geometry()

    def text(draw, image):
        draw.text((g["size"][0]/2, g["caption_y"]), "CABIN", CAPTION, font=font(14), anchor="ms")
        draw.text((g["unit_x"], g["baseline"]), "°C", CAPTION, font=font(20), anchor="ls")
    return pill(g["size"], text)


def small_geometry(tiny=False):
    """a value with a caption above it: the small ones (water, oil, gearbox) are 78% of the others"""
    cell = SIZES["small" if tiny else "normal"]
    pad_x, pad_y, gap = (11, 8, 6) if tiny else (PAD_X, PAD_Y, GAP)
    caption_size, unit_size = (11, 14) if tiny else (14, 18)
    digit_h = _measure(cell[1])
    row = 3*cell[0] + gap + text_width("°C", unit_size)
    caption = max(text_width(word, caption_size) for word in ("WATER", "OIL", "GEARBOX", "BATTERY", "EXHAUST"))
    content = max(row, caption)
    head = text_height("EXHAUST", caption_size)
    size = (pad_x*2 + content, pad_y*2 + head + gap + digit_h)
    left = pad_x + (content - row) // 2
    base = pad_y + head + gap + digit_h
    return {"size": size, "digits": (left, base - digit_h - cell_top(cell)), "baseline": base, "cell": cell,
            "unit_x": left + 3*cell[0] + gap, "caption_y": pad_y + head, "caption_size": caption_size,
            "unit_size": unit_size}


def small_pill(caption, unit, tiny=False):
    g = small_geometry(tiny)

    def text(draw, image):
        draw.text((g["size"][0]/2, g["caption_y"]), caption, CAPTION, font=font(g["caption_size"]), anchor="ms")
        draw.text((g["unit_x"], g["baseline"]), unit, CAPTION, font=font(g["unit_size"]), anchor="ls")
    return pill(g["size"], text)


def gear_geometry():
    """the gear pill: a caption and one figure (the small size, like the gearbox value above it)"""
    cell = SIZES["small"]
    pad_x, pad_y, gap = 11, 8, 6
    caption = text_width("GEAR", 11)
    head = text_height("EXHAUST", 11)
    digit_h = _measure(cell[1])
    size = (pad_x*2 + max(caption, cell[0]), pad_y*2 + head + gap + digit_h)
    return {"size": size, "baseline": pad_y + head + gap + digit_h, "caption_y": pad_y + head, "cell": cell}


def gear_images():
    """the pill with 0 to 9, a dash, P/R/N/D and, last, nothing; every picture is the size of the pill"""
    g = gear_geometry()
    face = font(g["cell"][1], "Bold")
    for char in "0123456789\u2212":
        def text(draw, image, char=char):
            draw.text((g["size"][0]/2, g["caption_y"]), "GEAR", CAPTION, font=font(11), anchor="ms")
            draw.text((g["size"][0]/2, g["baseline"]), char, WHITE, font=face, anchor="ms")
        yield pill(g["size"], text)
    yield Image.new("RGBA", g["size"])
    for char in "PRND":
        def text_sym(draw, image, char=char):
            draw.text((g["size"][0]/2, g["caption_y"]), "GEAR", CAPTION, font=font(11), anchor="ms")
            draw.text((g["size"][0]/2, g["baseline"]), char, WHITE, font=face, anchor="ms")
        yield pill(g["size"], text_sym)


def value_geometry(caption, unit, tiny=False):
    """like small_geometry for any caption: the pill widens when the caption is wider than the figures"""
    cell = SIZES["small" if tiny else "normal"]
    pad_x, pad_y, gap = (11, 8, 6) if tiny else (PAD_X, PAD_Y, GAP)
    caption_size, unit_size = (11, 14) if tiny else (14, 18)
    row = 3*cell[0] + gap + text_width(unit, unit_size)
    content = max(row, text_width(caption, caption_size))
    head = text_height("EXHAUST", caption_size)
    digit_h = _measure(cell[1])
    size = (pad_x*2 + content, pad_y*2 + head + gap + digit_h)
    left = pad_x + (content - row) // 2
    base = pad_y + head + gap + digit_h
    return {"size": size, "digits": (left, base - digit_h - cell_top(cell)), "baseline": base, "cell": cell,
            "unit_x": left + 3*cell[0] + gap, "caption_y": pad_y + head, "caption_size": caption_size,
            "unit_size": unit_size}


def value_pill(caption, unit, tiny=False):
    g = value_geometry(caption, unit, tiny)

    def text(draw, image):
        draw.text((g["size"][0]/2, g["caption_y"]), caption, CAPTION, font=font(g["caption_size"]), anchor="ms")
        draw.text((g["unit_x"], g["baseline"]), unit, CAPTION, font=font(g["unit_size"]), anchor="ls")
    return pill(g["size"], text)


def dpf_geometry():
    """the filter picture on a pill; the soot value sits on the body of the filter"""
    size = (DPF_ICON[0] + 2*PAD_X, DPF_ICON[1] + 2*PAD_Y)
    cell = SIZES["soot"]
    body = DPF_ICON[0] * 0.346                       # the middle of the filter body in the picture
    unit = text_width("g", 20)
    block = 3*cell[0] + 3 + unit                     # three figures and the unit
    left = body - block/2                            # in the picture
    middle = DPF_ICON[1] / 2
    return {"size": size, "icon": (PAD_X, PAD_Y), "cell": cell, "block": block,
            "digits": (round(PAD_X + left), round(PAD_Y + middle - cell[1]/2)),
            "unit_x": left + 3*cell[0] + 3, "baseline": middle - cell[1]/2 + baseline(cell)}


def dpf_pill():
    return pill(dpf_geometry()["size"])


def dpf_icons():
    """the user's particulate filter picture in one colour per state: none, unknown, fine, regenerating or full;
    a dark patch on its body keeps the soot figures readable over the grid"""
    source = Image.open(HERE / "dpf.png").convert("RGBA")
    mask = source.getchannel("A").point(lambda v: 255 if v > 128 else 0)
    box = mask.getbbox()
    mask = source.getchannel("A").crop(box).filter(ImageFilter.MaxFilter(3))   # a hair bolder: it is shown small
    mask = mask.resize((DPF_ICON[0]*3, DPF_ICON[1]*3), Image.Resampling.LANCZOS).resize(DPF_ICON, Image.Resampling.LANCZOS)
    g = dpf_geometry()
    left = g["digits"][0] - PAD_X
    yield Image.new("RGBA", DPF_ICON)
    for color in ("#7d8794", GREEN, "#e7222e"):
        icon = Image.new("RGBA", DPF_ICON, color)
        icon.putalpha(mask)
        patch = Image.new("RGBA", (DPF_ICON[0]*4, DPF_ICON[1]*4))
        ImageDraw.Draw(patch).rounded_rectangle((round((left - 5)*4), round((DPF_ICON[1]/2 - 12)*4),
                                                 round((left + g["block"] + 5)*4), round((DPF_ICON[1]/2 + 12)*4)),
                                                radius=36, fill=(7, 9, 12, 220))
        icon.alpha_composite(patch.resize(DPF_ICON, Image.Resampling.LANCZOS))
        ImageDraw.Draw(icon).text((g["unit_x"], g["baseline"]), "g", WHITE, font=font(20), anchor="ls")
        yield icon


AMBER = "#ffb020"


def digits(color=WHITE, kind="normal"):
    cell = SIZES[kind]
    face = font(cell[1], "Bold")
    for char in "0123456789\u2212 ":
        image = Image.new("RGBA", cell)
        ImageDraw.Draw(image).text((cell[0]//2, baseline(cell)), char, color, font=face, anchor="ms")
        yield image


def points(color=WHITE):
    image = Image.new("RGBA", (PW, GH))
    ImageDraw.Draw(image).text((PW//2, GH-4), ".", color, font=font(GH, "Bold"), anchor="ms")
    yield image
    yield Image.new("RGBA", (PW, GH))


RING = 68                  # the outer radius of the G circle
RING_SIZE = (2*RING + 20, 2*RING + 20)
RING_CENTRE = (RING_SIZE[0] // 2, RING + 10)


def ring():
    image = Image.new("RGBA", RING_SIZE)
    big = Image.new("RGBA", (RING_SIZE[0]*4, RING_SIZE[1]*4))
    draw = ImageDraw.Draw(big)
    cx, cy = RING_CENTRE[0]*4, RING_CENTRE[1]*4
    for fraction, color in ((1.0, "#ffffff2a"), (0.84, "#e7222e8c"), (0.45, "#ffffff44")):
        r = RING*4*fraction
        draw.ellipse((cx-r, cy-r, cx+r, cy+r), outline=color, width=6)
    draw.line((cx-RING*4, cy, cx+RING*4, cy), fill="#ffffff22", width=4)
    draw.line((cx, cy-RING*4, cx, cy+RING*4), fill="#ffffff22", width=4)
    image.alpha_composite(big.resize(RING_SIZE, Image.Resampling.LANCZOS))
    draw = ImageDraw.Draw(image)
    cx, cy = RING_CENTRE
    # acceleration up, braking down, right and left at the sides
    draw.text((cx+10, cy-RING+17), "ACCEL", CAPTION, font=font(13), anchor="ls")
    draw.text((cx+10, cy+RING-8), "BRAKE", CAPTION, font=font(13), anchor="ls")
    draw.text((cx+RING-8, cy+17), "R", CAPTION, font=font(13), anchor="rs")
    draw.text((cx-RING+8, cy+17), "L", CAPTION, font=font(13), anchor="ls")
    return image


ARM_LENGTH, ARM_WIDTH = 50, 8


def arms():
    """four sets of 120 images (accelerating, braking, right, left): the lit segments and a blue marker on the peak,
    which is never below them; segments grow away from the centre"""
    pitch = (ARM_LENGTH + 1) / SEGMENTS
    sets = []
    for angle in (90, 270, 0, 180):   # accelerating grows up, braking down, right to the right, left to the left
        frames = []
        for peak in range(SEGMENTS + 1):
            for lit in range(peak + 1):
                image = Image.new("RGBA", (ARM_LENGTH*4, ARM_WIDTH*4))
                draw = ImageDraw.Draw(image)
                for i in range(SEGMENTS):
                    x0, x1 = round(i*pitch*4), round(((i+1)*pitch-1)*4)
                    color = (RED if i >= 11 else WHITE) if i < lit else LIGHT if i == peak-1 and peak > lit else OFF
                    draw.rectangle((x0, 0, x1, ARM_WIDTH*4-1), fill=color)
                frame = image.resize((ARM_LENGTH, ARM_WIDTH), Image.Resampling.BOX)
                frames.append(frame.rotate(angle, expand=True))
        sets.append(frames)
    return sets


OLD_PILLS = ("tire0", "tire1", "tire2", "tire3", "cabin", "water", "oil", "gearbox", "gear", "battery", "exhaust")


def split_at(car):
    """where the wheel values (and the interior temperature) go in split screen: a point of the car picture and how far
    it is moved out"""
    places = {"cabin_temp": (car.cabin, 0)}
    for i, wheel in enumerate(("tire_fl", "tire_fr", "tire_rl", "tire_rr")):
        places[wheel] = places[wheel + "_psi"] = (car.tyres[i], tyre_out(car, i))
    return places


def tyre_out(car, i):
    """how far the pressure of wheel i is moved out: down for the two wheels at the bottom, up for the others"""
    return TIRE_OUT[0] if car.tyres[i][1] > car.tyres[i ^ 1][1] else TIRE_OUT[1]


def saved_data(path=POSITIONS):
    try:
        data = json.loads(Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}
    return data if isinstance(data, dict) else {}


class Panel(SportPanel):
    def __init__(self, positions=None, texts=None, drive=None):
        super().__init__(Path(__file__).resolve().parents[1] / "page/template.xml")
        # positions / texts given (the editor passes empty ones): that is the whole layout, not the file
        self.data = saved_data() if positions is None and texts is None else {}
        self.saved = saved_positions() if positions is None else positions
        self.texts = saved_texts() if texts is None else texts
        self.rhd = (drive or cars.drive_side(self.data)) == "rhd"
        self.car = cars.custom(self.data) or (F10_RHD if self.rhd else F10)
        self.slots = {}     # name -> (x, y, width, height) of what the old pills are by default, in the full layout
        self.models = 200   # the next model number
        self.plan_text = ""   # plan.cfg, set by generate()

    def spot(self, name, default, size):
        """where a drawing (the G circle, the filter) goes in the full layout: the user's place, kept on the page, or the default"""
        x, y = default
        if name in self.saved:
            x, y = self.saved[name]
            x, y = min(max(x, 0), 1024 - size[0]), min(max(y, 0), 374 - size[1])
        return x, y

    def put(self, model, image, x, y, split_x=None, split_y=None):
        """place a model in the full layout and, when given, in split screen"""
        self.split = False
        self.place(model, image, round(x), round(y))
        if split_x is not None:
            self.split = True
            self.place(model, image, round(split_x), round(split_y))
            self.split = False

    def take(self, count):
        first, self.models = self.models, self.models + count
        return first

    def default_slots(self, full_offset, split_offset):
        """the places of the old pills when nothing is saved: top left corners in the full layout, and in split screen
        (wheels and interior) the points they follow; also the sizes of the old pictures (the editor shows them)"""
        def at(point):
            return (*to_page(point, FULL[1], full_offset, self.car), *to_page(point, SPLIT[1], split_offset, self.car))

        def corner(point, size, dy=0):
            fx, fy, sx, sy = at(point)
            w, h = size
            clamp = lambda x, y, width: (min(max(x - w/2, 0), width - w), min(max(y - h/2 + dy, 0), 374 - h))
            return clamp(fx, fy, 1024), clamp(sx, sy, 690)

        centred = lambda point, size: (round(point[0] - size[0]/2), round(point[1] - size[1]/2))
        slots = {"ring": (RING_AT[0] - RING_CENTRE[0], RING_AT[1] - RING_CENTRE[1], *RING_SIZE)}
        for i, point in enumerate(self.car.tyres):
            size = tire_geometry()["size"]
            slots["tire%d" % i] = (*map(round, corner(point, size, tyre_out(self.car, i))[0]), *size)
        size = cabin_geometry()["size"]
        slots["cabin"] = (*centred(CABIN_AT, size), *size)
        for name, point, tiny in (("water", WATER_AT, True), ("oil", OIL_AT, True), ("gearbox", GEARBOX_AT, True),
                                  ("exhaust", EXHAUST_AT, False), ("battery", BATTERY_AT, False)):
            size = small_geometry(tiny)["size"]
            slots[name] = (*centred(point, size), *size)
        size = gear_geometry()["size"]
        slots["gear"] = (*centred(GEAR_AT, size), *size)
        size = dpf_geometry()["size"]
        slots["dpf"] = (*centred(DPF_AT, size), *size)
        if self.car is F10_RHD:
            for name in [n for n in slots if not n.startswith("tire")]:
                x, y, w, h = slots[name]
                slots[name] = (MIRROR - x - w, y, w, h)
        return slots

    def arrangement(self):
        """the things on the page from the saved layout, bottom first: ("ring"|"dpf", name) or ("value", spec)"""
        data, gone = self.data, set(self.data.get("removed") or [])
        saved = [v for v in (data.get("values") or []) if isinstance(v, dict)]
        old, order = {}, {}
        for name in OLD_PILLS:
            changed = next((v for v in saved if v.get("builtin") == name), None)
            if changed:
                spec = plan.clean_value(changed)
            elif name in gone:
                continue
            else:
                p = data.get(name) if isinstance(data.get(name), dict) else {}
                raw = plan.preset(name)
                if plan.number(p.get("scale")):   # the old size slider
                    raw["height"] = plan.js_round(raw["height"] * plan.clamp(p["scale"], 0.5, 2))
                x, y = self.saved.get(name, self.slots[name][:2])
                raw.update(x=x, y=y, opacity=p.get("opacity"))
                spec = plan.clean_value(raw)
            if spec:
                spec["builtin"] = name
                old[name] = order["fix:" + name] = spec
        values = [old[v["builtin"]] if v.get("builtin") in old else plan.clean_value(v) for v in saved]
        for i, spec in enumerate(values):
            if spec:
                order["val:%d" % i] = spec
        for name in ("ring", "dpf"):
            if name not in gone:
                order["fix:" + name] = (name, None)
        everything = [("fix:" + n) for n in ("ring", "dpf") + OLD_PILLS] + \
                     ["val:%d" % i for i, spec in enumerate(values) if spec and not spec["builtin"]]
        first = [k for k in (data.get("order") if isinstance(data.get("order"), list) else []) if k in order]
        keys, seen = [], set()
        for k in first + [k for k in everything if k in order]:
            if id(order[k]) not in seen:   # an old pill is "fix:name" and also "val:i" when it was changed: one thing
                seen.add(id(order[k]))
                keys.append(k)
        return [order[k] if isinstance(order[k], tuple) else ("value", order[k]) for k in keys]

    def auto_split_spot(self, x, y, size, full_offset, split_offset, cfg=None):
        """map a full-screen position onto the 690x374 split screen, or use explicit split_x/split_y"""
        w, h = size
        if isinstance(cfg, dict) and plan.number(cfg.get("split_x")) and plan.number(cfg.get("split_y")):
            sx, sy = round(cfg["split_x"]), round(cfg["split_y"])
        else:
            sx = round(split_offset[0] + (x - full_offset[0]) * (SPLIT[1] / FULL[1]))
            sy = round(y)
        return min(max(sx, 0), 690 - w), min(max(sy, 0), 374 - h)

    def generate(self, target):
        full, full_offset = backdrop(FULL[0], FULL[1], CAR_LEFT_RHD if self.car is F10_RHD else CAR_LEFT, self.car)
        split, split_offset = backdrop(SPLIT[0], SPLIT[1], car=self.car)
        self.slots = self.default_slots(full_offset, split_offset)
        things = self.arrangement()
        draw_texts(full, self.texts)
        split_texts = []
        for t in self.texts:
            if t.get("split"):
                sx = t["split_x"] if t.get("split_x") is not None else round(split_offset[0] + (t["x"] - full_offset[0]) * (SPLIT[1] / FULL[1]))
                sy = t["split_y"] if t.get("split_y") is not None else t["y"]
                split_texts.append(dict(t, x=min(max(sx, 0), 686), y=min(max(sy, 8), 374)))
        if split_texts:
            draw_texts(split, split_texts)
        self.add(number("car"), [full, split])
        self.place(number("backdrop"), number("car"), 0, 0)
        self.split = True
        self.place(number("backdrop_split"), number("car") + 1, 0, 0)
        self.split = False

        pictures = plan.Pictures()
        has_ring = any(kind == "ring" for kind, _ in things)
        has_dpf = any(kind == "dpf" for kind, _ in things)
        fixed = {}
        if has_ring:
            fixed["ring"] = self.take(5)
            fixed["arms"] = fixed["ring"] + 1
            self.add(number("ring_image"), [ring(), Image.new("RGBA", RING_SIZE)])
            for i, frames in enumerate(arms()):
                self.add(number("arms") + i*number("arm_set"), frames)
            self.add(number("arm_hidden"), [Image.new("RGBA", (ARM_LENGTH, ARM_WIDTH)), Image.new("RGBA", (ARM_WIDTH, ARM_LENGTH))])
        fixed["lights_front"] = self.take(2)
        fixed["lights_rear"] = fixed["lights_front"] + 1
        if has_dpf:
            fixed["dpf_pill"] = self.take(1)
            fixed["dpf_dot"] = self.take(1)
            fixed["soot"] = self.take(3)
            self.add(number("soot_digits"), digits(WHITE, "soot"))
            self.add(number("dpf_pill_image"), [dpf_pill(), Image.new("RGBA", dpf_geometry()["size"])])
            self.add(number("dot_blank"), dpf_icons())
        fixed["doors"] = self.take(4)
        # what runs off the left edge of the screen is cut away
        nose_left = self.car is not F10_RHD
        cut = lambda area: max(0, -round(to_page((area[0] - EXTRA, 0), FULL[1], full_offset, self.car)[0]))
        front = lights(self.car.lights_front, FULL[1], nose_left, cut(self.car.lights_front) if nose_left else 0, self.car)
        rear = lights(self.car.lights_rear, FULL[1], not nose_left, 0 if nose_left else cut(self.car.lights_rear), self.car)
        self.add(number("front_on"), [front, Image.new("RGBA", front.size)])
        self.add(number("rear_on"), [rear, Image.new("RGBA", rear.size)])
        self.doors = []   # per door model: the pictures and the page position, in the order of the models
        for layout_scale, offset in ((FULL[1], full_offset), (SPLIT[1], split_offset)):
            for side in range(2):
                pictures_, start = door_pictures(side, layout_scale, self.car)
                self.doors.append((pictures_, start, layout_scale, offset))
        for i, (frames, start, layout_scale, offset) in enumerate(self.doors):
            self.add(number("door_images") + 4 * i, frames)

        # the models of the values
        rows, placed = [], []
        taken = set()
        for kind, spec in things:
            if kind != "value":
                continue
            geo = plan.geometry(spec)
            pill = self.take(1) if spec["pill"] else 0
            first = self.take(spec["cells"])
            row = plan.plan_value(spec, geo, pictures, first, pill)
            rows.append(row)
            placed.append((spec, geo, row))
        self.images.update(pictures.images)
        count = self.models - 200
        if count + 2 > 60:
            raise ValueError("the page has %d images, 60 is all iDrive draws: delete something in the editor" % (count + 2))
        self.layout(full_offset, split_offset, things, placed, fixed, full, split)
        self.plan_text = plan.text({"models": count, "fixed": fixed, "values": rows})
        return self.save(target)

    def layout(self, full_offset, split_offset, things, placed, fixed, full, split):
        # the open doors lie right over the car, below everything else
        for i, (frames, start, layout_scale, offset) in enumerate(self.doors):
            x, y = to_page(start, layout_scale, offset, self.car)
            width, height = frames[0].size
            x, y = round(x), round(y)
            assert x >= 0
            top, bottom = max(0, -y), max(0, y + height - 374)   # what leaves the page at the top or the bottom is cut off
            if top or bottom:
                for k in range(4):
                    self.images[number("door_images") + 4 * i + k] = self.images[number("door_images") + 4 * i + k].crop((0, top, width, height - bottom))
                y = max(y, 0)
            self.split = i >= 2
            self.place(fixed["doors"] + i, number("door_images") + 4 * i, x, y)
            self.split = False
        # the lights of the lit picture, in the full layout only
        for model, image, area, beyond in ((fixed["lights_front"], number("front_off"), self.car.lights_front, EXTRA if self.car is not F10_RHD else 0),
                                           (fixed["lights_rear"], number("rear_off"), self.car.lights_rear, 0 if self.car is not F10_RHD else EXTRA)):
            x, y = to_page((area[0] - beyond, area[1]), FULL[1], full_offset, self.car)
            self.put(model, image, max(0, x), y)
        values = iter(placed)
        split_seen = set()
        for kind, spec in things:
            if kind == "ring":
                rx, ry = self.spot("ring", self.slots["ring"][:2], RING_SIZE)
                rcfg = self.data.get("ring") if isinstance(self.data.get("ring"), dict) else {}
                rsx, rsy = self.auto_split_spot(rx, ry, RING_SIZE, full_offset, split_offset, rcfg) if rcfg.get("split") is True else (None, None)
                self.put(fixed["ring"], number("ring_image"), rx, ry, rsx, rsy)
                cx, cy = RING_CENTRE
                hw = ARM_WIDTH // 2
                spots = ((cx - hw, cy - 12 - ARM_LENGTH, 0), (cx - hw, cy + 12, 1),          # accelerating up, braking down
                         (cx + 12, cy - hw, 2), (cx - 12 - ARM_LENGTH, cy - hw, 3))          # right and left
                for i, (ax, ay, n) in enumerate(spots):
                    self.put(fixed["arms"] + i, number("arms") + n*number("arm_set"), rx + ax, ry + ay,
                             None if rsx is None else rsx + ax, None if rsy is None else rsy + ay)
            elif kind == "dpf":
                g = dpf_geometry()
                fx, fy = self.spot("dpf", self.slots["dpf"][:2], g["size"])
                dcfg = self.data.get("dpf") if isinstance(self.data.get("dpf"), dict) else {}
                dsx, dsy = self.auto_split_spot(fx, fy, g["size"], full_offset, split_offset, dcfg) if dcfg.get("split") is True else (None, None)
                self.put(fixed["dpf_pill"], number("dpf_pill_image"), fx, fy, dsx, dsy)
                ix, iy = g["icon"]
                self.put(fixed["dpf_dot"], number("dot_gray"), fx + ix, fy + iy,
                         None if dsx is None else dsx + ix, None if dsy is None else dsy + iy)
                left, top = g["digits"]
                for i in range(3):
                    offset = left + (2 - i) * g["cell"][0]
                    self.put(fixed["soot"] + i, number("soot_digits") + (10 if i == 0 else 11), fx + offset, fy + top,
                             None if dsx is None else dsx + offset, None if dsy is None else dsy + top)
            else:
                self.value(*next(values), split_seen, full, split, full_offset, split_offset)

    def value(self, spec, geo, row, split_seen, full, split, full_offset, split_offset):
        width, height = geo["size"]
        x = min(max(spec["x"], 0), 1024 - width)
        y = min(max(spec["y"], 0), 374 - height)
        # in split screen the wheels and the interior temperature follow the car by default; any value can also opt in or out
        sx = sy = None
        follows = split_at(self.car)
        slot_key = spec["metric"].replace("_psi", "")
        if spec.get("split") is False:
            sx = sy = None
        elif spec["metric"] in follows and slot_key not in split_seen and (spec.get("split") is None or
                (spec.get("split_x") is None or spec.get("split_y") is None)):
            split_seen.add(slot_key)
            if spec.get("split_x") is not None and spec.get("split_y") is not None:
                sx = min(max(spec["split_x"], 0), 690 - width)
                sy = min(max(spec["split_y"], 0), 374 - height)
            else:
                point, dy = follows[spec["metric"]]
                px, py = to_page(point, SPLIT[1], split_offset, self.car)
                sx, sy = min(max(px - width/2, 0), 690 - width), min(max(py - height/2 + dy, 0), 374 - height)
        elif spec.get("split") is True:
            sx, sy = self.auto_split_spot(x, y, (width, height), full_offset, split_offset, spec)
        if not spec["pill"]:   # the name and the unit are drawn into the picture of the car
            plan.draw_texts(full, geo["texts"], (x, y), spec["opacity"])
            if sx is not None:
                plan.draw_texts(split, geo["texts"], (round(sx), round(sy)), spec["opacity"])
        else:
            self.put(row["pill_model"], row["pill_image"], x, y, sx, sy)
        top = geo["rise"]
        for i, cell in enumerate(geo["cells"]):
            wide = i == row["point"]
            left = cell - (geo["pw"] if wide else 0)
            base = row["psets"][0] if wide else row["sets"][0]
            # what the description installs is what the page shows with no data: a dash in the ones and the decimals
            blank = base + (10 if len(geo["cells"]) - 1 - i <= row["decimals"] else 11)
            cy = max(0, geo["base"] - top)
            self.put(row["first_cell"] + i, blank, x + left, y + cy,
                     None if sx is None else sx + left, None if sy is None else sy + cy)
