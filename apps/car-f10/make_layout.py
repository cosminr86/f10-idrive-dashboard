# SPDX-License-Identifier: GPL-3.0-only
"""Everything on the page that follows the layout (panel/layout.json): the description, the pictures, the texts and the
plan the page library reads (plan.cfg). It needs Python with Pillow only - no QNX SDP and no file of the head unit - so a
new layout can be put into an app that is already built.

usage: python apps/car-f10/make_layout.py --out <folder>
"""
import argparse
import io
from pathlib import Path
import sys
from xml.sax.saxutils import escape
from zipfile import ZipFile, ZIP_DEFLATED

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
NAME = "CarF10"
for folder in (ROOT / "tools/build", ROOT / "platform/sport-page/panel", HERE / "panel"):
    sys.path.insert(0, str(folder))
from layout import Panel, app_name, number
from PIL import Image
from idrive_page import build_images, LANGUAGES

# the head unit showed an empty page with an archive of 1.26 MB: HmiMain3D (CHmiIntegrator.cpp, line 1458) refuses any
# resource file above 0xFA000 = 1,024,000 bytes ("Resource too large"); upstream keeps 900,000 as its own margin.
# The pictures are stored with a palette of 256 colours (with transparency), which keeps the archive small
IMAGE_LIMIT = 1_015_000   # 9 kB under the 1,024,000 of HmiMain3D
# the files this makes; together with the built library and reader they are the app
FILES = (f"{NAME}.xml", f"{NAME}_ALL_Images.zip", f"{NAME}_ALL_Texts.zip", "plan.cfg")


def zipped(choice):
    """the size of the archive with these pictures"""
    stream = io.BytesIO()
    with ZipFile(stream, "w", ZIP_DEFLATED) as archive:
        for image_id, data in choice.items():
            archive.writestr(f"{image_id}.png", data)
    return len(stream.getvalue())


def palette(frames, limit=IMAGE_LIMIT):
    """every picture as the smaller of its palette form (256 colours with transparency) and its
    lossless form; then the pictures that show all the time (the car, the lights) go back to lossless, in this order, while
    the archive fits."""
    lossless, choice = {}, {}
    for image_id, frame in frames:
        picture = Image.open(io.BytesIO(frame)).convert("RGBA")
        small = io.BytesIO()
        picture.quantize(256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE).save(small, "PNG", optimize=True)
        lossless[image_id] = frame
        choice[image_id] = min((small.getvalue(), frame), key=len)
    for image_id in (number("car"), number("front_on"), number("rear_on"), number("car_split")):
        if image_id in choice and choice[image_id] is not lossless[image_id]:
            kept = choice[image_id]
            choice[image_id] = lossless[image_id]
            if zipped(choice) >= limit - 1000:
                choice[image_id] = kept
    exact = sum(choice[i] is lossless[i] for i in choice)
    print(f"{exact} of {len(choice)} pictures kept lossless")
    yield from choice.items()


def make(folder):
    """writes FILES into the folder; ValueError when iDrive could not show this layout"""
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    panel = Panel()
    pictures = list(panel.generate(folder / f"{NAME}.xml"))
    (folder / "plan.cfg").write_text(panel.plan_text, encoding="ascii", newline="\n")
    build_images(folder / f"{NAME}_ALL_Images.zip", palette(pictures), IMAGE_LIMIT)
    title = app_name()
    if title != "Dashboard":   # the name chosen in the editor, in the menu entry and in the title of the page
        xml = folder / f"{NAME}.xml"
        xml.write_text(xml.read_text(encoding="utf-8").replace('text="Dashboard"', f'text="{escape(title, {chr(34): "&quot;"})}"'),
                       encoding="utf-8")
    with ZipFile(folder / f"{NAME}_ALL_Texts.zip", "w", ZIP_DEFLATED) as texts:
        for language in LANGUAGES:
            texts.writestr(language + ".txt", f"100000={language}\n1={title}\n2={title}\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    try:
        make(args.out)
    except ValueError as e:
        sys.exit(f"This layout cannot be used: {e}")


if __name__ == "__main__":
    main()
