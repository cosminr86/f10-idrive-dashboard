# SPDX-License-Identifier: GPL-3.0-only
"""The car drawn on the page: the F10 the project comes with, or another one the editor put into layout.json ("car").

Every car is kept in the same frame of 1344 x 756 pixels, seen from above with its nose to the left and the driver's
side at the bottom. The editor does the preparation (size, position, transparent ground, open doors, lights), so here a
custom car is only checked and unpacked. See docs/CARS.md.
"""
import base64
import binascii
import io

from PIL import Image

FRAME = (1344, 756)
PICTURE_LIMIT = 8_000_000   # characters of one picture in layout.json
DOORS = 4                   # driver, passenger, rear on the driver's side, rear on the passenger's side


class Car:
    """source: the car with its lights off and doors shut, on a transparent ground; lit: the same with the lights on;
    box: where the car is in the frame; doors(side): what the two open doors of a side draw over the car, side 0 the
    driver's and 1 the passenger's; tyres: front left, front right, rear left, rear right"""

    def __init__(self, source, lit, box, tyres, cabin, lights_front, lights_rear, doors):
        self.source, self.lit, self.box, self.tyres, self.cabin = source, lit, tuple(box), tyres, cabin
        self.lights_front, self.lights_rear, self.doors = lights_front, lights_rear, doors
        self.wire = source.crop(self.box)


def picture(value, what):
    if not isinstance(value, str) or len(value) > PICTURE_LIMIT:
        raise ValueError(f"the car picture '{what}' is missing or too large")
    head, _, body = value.partition(",")
    if head not in ("data:image/png;base64", "data:image/webp;base64"):
        raise ValueError(f"the car picture '{what}' is not a PNG or WebP picture")
    try:
        image = Image.open(io.BytesIO(base64.b64decode(body, validate=True)))
        if image.size != FRAME:   # before decoding the pixels
            raise ValueError(f"the car picture '{what}' is not {FRAME[0]} x {FRAME[1]}")
        return image.convert("RGBA")
    except (OSError, binascii.Error):
        raise ValueError(f"the car picture '{what}' cannot be read")


def point(value, what):
    if (not isinstance(value, list) or len(value) != 2
            or not all(isinstance(v, (int, float)) and not isinstance(v, bool) for v in value)
            or not (0 <= value[0] <= FRAME[0] and 0 <= value[1] <= FRAME[1])):
        raise ValueError(f"the car's point '{what}' is not on the picture")
    return round(value[0]), round(value[1])


def box_of(value):
    if not isinstance(value, list) or len(value) != 4 or not all(type(v) is int for v in value):
        raise ValueError("the car's outline is missing")
    x0, y0, x1, y1 = value
    width, height = x1 - x0, y1 - y0
    if not (0 <= x0 and 0 <= y0 and x1 <= FRAME[0] and y1 <= FRAME[1] and width >= 900 and 200 <= height <= 620
            and width >= 1.4 * height):
        raise ValueError("the car must be seen from above, lying across the picture with its nose to the left")
    return x0, y0, x1, y1


def drive_side(data):
    """'rhd' when right-hand drive was chosen in the editor, otherwise 'lhd'"""
    return "rhd" if isinstance(data, dict) and data.get("drive_side") == "rhd" else "lhd"


def custom(data):
    """the car of a saved layout, or None when the layout does not name one"""
    spec = data.get("car") if isinstance(data, dict) else None
    if spec is None:
        return None
    if not isinstance(spec, dict) or spec.get("version") != 1:
        raise ValueError("the car in this layout was made by another version of the editor")
    box = box_of(spec.get("box"))
    x0, y0, x1, y1 = box
    source = picture(spec.get("off"), "lights off")
    lit = picture(spec.get("lit"), "lights on")
    tyres = spec.get("tyres")
    if not isinstance(tyres, list) or len(tyres) != 4:
        raise ValueError("the car needs the four wheel points")
    tyres = [point(p, "wheel") for p in tyres]
    cabin = point(spec.get("cabin"), "cabin")
    doors = spec.get("doors")
    if not isinstance(doors, list) or len(doors) != DOORS:
        raise ValueError("the car needs the list of its four doors")
    empty = Image.new("RGBA", FRAME)
    layers = [empty if d is None else picture(d, "door %d" % (i + 1)) for i, d in enumerate(doors)]
    # the lights are cut out of the lit picture at the nose and at the tail, with room for the glow around the car
    top, bottom = max(0, y0 - 40), min(FRAME[1], y1 + 40)
    front = (0, top, x0 + round((x1 - x0) * 0.15), bottom)
    rear = (x1 - round((x1 - x0) * 0.13), top, FRAME[0], bottom)
    rhd = drive_side(data) == "rhd" and spec.get("drive_side") != "rhd"

    def door_layers(side):
        slot = 1 - side if rhd else side
        pair = [layers[slot], layers[2 + slot]]
        boxes = [b for b in (p.getchannel("A").getbbox() for p in pair) if b]
        if boxes:
            area = (min(b[0] for b in boxes), min(b[1] for b in boxes), max(b[2] for b in boxes), max(b[3] for b in boxes))
        else:
            area = (x0, y0, x0 + 8, y0 + 8)   # a car without doors: nothing is ever drawn
        return pair, area

    return Car(source, lit, box, tyres, cabin, front, rear, door_layers)
