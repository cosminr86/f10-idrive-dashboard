# SPDX-License-Identifier: GPL-3.0-only
# an installed image database and the matching Classic model positions of a Sport page
import io
import xml.etree.ElementTree as ET

from draw import captions, glyphs
from first_start_notice import with_notice
import split_screen


class Panel:
    def __init__(self, template):
        self.tree = ET.parse(template)
        self.images = {}
        self.items = self.tree.find(".//components")
        self.spots = {}
        self.split = False  # place() positions an image in the full layout or, when set, in split screen

    def add(self, base, images):
        for index, image in enumerate(images, base):
            assert index not in self.images
            self.images[index] = image

    # a model placed in one layout only is hidden in the other
    def place(self, model, image, x, y):
        w, h = self.images[image].size
        assert 0 <= x <= (split_screen.WIDTH if self.split else 1024) - w and 0 <= y <= 374 - h
        if model not in self.spots:
            models = self.tree.find(".//models")
            ET.SubElement(models, "imageIdModel", id=str(model), imageId=str(image))
            self.spots[model] = (w, h), {}
        size, places = self.spots[model]
        assert size == (w, h) and self.split not in places
        places[self.split] = x+4, y+8

    def move(self, models, dx, dy):
        for model in models:
            size, places = self.spots[model]
            x, y = places[False]
            assert 4 <= x+dx <= split_screen.WIDTH + 4 - size[0] and 8 <= y+dy <= 382 - size[1] and True not in places
            places[True] = x+dx, y+dy

    def widgets(self):
        for model, ((w, h), places) in self.spots.items():
            widget = ET.SubElement(self.items, "image", id=str(100 + model), model=str(model))
            props = ET.SubElement(widget, "properties")
            for key, value in ((1, "true"), (2, "false"), (3, "true"), (39, 0), (9, w), (10, h)):
                ET.SubElement(props, "property", id=str(key), value=str(value))
            full, split = (places.get(layout, (split_screen.HIDDEN, None)) for layout in (False, True))
            split_screen.position(props, 20, full[0], split[0])
            split_screen.position(props, 21, full[1] or split[1], split[1] or full[1])

    def number(self, model, base, left, baseline, width, size, caption=None):
        self.add(base, glyphs(width, size))
        for i in range(4 if caption else 3):
            x = left + (i if caption else 2-i)*width
            self.place(model+i, base + (10 if i == 0 else 11), x, baseline-size+4)
        if caption:
            unit, text = caption
            self.add(base+12, captions(text, width))
            self.place(unit, base+12, left+width, baseline-21)

    # writes the description to target and yields each installed image as PNG bytes
    def save(self, target):
        self.widgets()
        target.write_bytes(with_notice(self.tree.getroot()))
        for index, image in self.images.items():
            stream = io.BytesIO()
            image.save(stream, "PNG", optimize=True)
            yield index, stream.getvalue()
