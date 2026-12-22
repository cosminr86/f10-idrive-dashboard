# SPDX-License-Identifier: GPL-3.0-only
# build the car page (drive and engine screens) and this app's copy of the QNX reader
import argparse
import io
import os
from pathlib import Path
import shutil
import subprocess
from xml.sax.saxutils import escape
import sys
import tempfile
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUT = ROOT / "build/car-f10"
NAME = "CarF10"
sys.path.insert(0, str(ROOT / "tools/build"))
sys.path.insert(0, str(ROOT / "platform/sport-page/panel"))
sys.path.insert(0, str(HERE / "panel"))
from layout import Panel, app_name, number
from PIL import Image
import qnx_toolchain as qnx
from idrive_page import build_images, build_library, write_symbols, LANGUAGES

PROGRAMS = ("nbt_sport",)
# the head unit showed an empty page with an archive of 1.26 MB: HmiMain3D (CHmiIntegrator.cpp, line 1458) refuses any
# resource file above 0xFA000 = 1,024,000 bytes ("Resource too large"); upstream keeps 900,000 as its own margin.
# The pictures are stored with a palette of 256 colours (with transparency), which keeps the archive small
IMAGE_LIMIT = 1_015_000   # 9 kB under the 1,024,000 of HmiMain3D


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


def page(args, stage):
    shared = ROOT / "platform/sport-page"
    units = ("page.cpp", "visit.cpp", "subscriptions.cpp", "tick.cpp")
    sources = [HERE / "page/entry.cpp", *(shared / f for f in units)]
    library = stage / f"lib{NAME}.so"
    # the layout first: it writes page/plan.hpp, which the page code is compiled with
    pictures = list(Panel().generate(stage / f"{NAME}.xml"))
    nm, providers = build_library(args, library, sources)
    write_symbols(library, nm, providers, stage / "symbols.txt")
    build_images(stage / f"{NAME}_ALL_Images.zip", palette(pictures), IMAGE_LIMIT)
    title = app_name()
    if title != "Dashboard":   # the name chosen in the editor, in the menu entry and in the title of the page
        xml = stage / f"{NAME}.xml"
        xml.write_text(xml.read_text(encoding="utf-8").replace('text="Dashboard"', f'text="{escape(title, {chr(34): "&quot;"})}"'),
                       encoding="utf-8")
    shutil.copyfile(HERE / f"page/{NAME}.manifest", stage / f"{NAME}.manifest")
    shutil.copyfile(HERE / "dpf-dids.cfg", stage / "dpf-dids.cfg")
    with ZipFile(stage / f"{NAME}_ALL_Texts.zip", "w", ZIP_DEFLATED) as texts:
        for language in LANGUAGES:
            texts.writestr(language + ".txt", f"100000={language}\n1={title}\n2={title}\n")


def package(stage, folder):
    payload = folder / "payload"
    payload.mkdir(exist_ok=True)
    with ZipFile(folder / f"{NAME}.zip", "w") as archive:
        for path in sorted(stage.iterdir()):
            if path.name != "symbols.txt":
                info = ZipInfo(f"{NAME}/" + path.name)
                info.create_system = 3
                info.external_attr = (0o100755 if path.name in PROGRAMS else 0o100644) << 16
                archive.writestr(info, path.read_bytes(), compress_type=ZIP_DEFLATED)
            path.replace(payload / path.name)


def main():
    parser = argparse.ArgumentParser()
    source = parser.add_mutually_exclusive_group()
    source.add_argument("--hu", type=Path, help="root of the extracted NBT filesystem")
    source.add_argument("--fw", type=Path, default=ROOT / "local/hmi-libs", help="two Classic framework libraries")
    args = parser.parse_args()
    args.sdp = qnx.sdp_root()
    args.fw = (args.hu / "opt/hmi/lib" if args.hu else args.fw).resolve()
    qnx.use_toolchain()
    folder = OUT / "page"
    folder.mkdir(exist_ok=True, parents=True)
    os.environ["TMP"] = os.environ["TEMP"] = str(folder)
    reader = [HERE / "reader/build.py", "--files", HERE / "reader/files.cpp", "--out", OUT / "reader",
              "--dids", "/var/opt/hmi/data/rw/Plugins/CarF10/dpf-dids.cfg"]
    subprocess.run([sys.executable, "-B", *reader], cwd=ROOT, check=True)
    with tempfile.TemporaryDirectory(dir=folder) as temp:
        stage = Path(temp)
        page(args, stage)
        shutil.copyfile(OUT / "reader/nbt_sport", stage / "nbt_sport")
        package(stage, folder)
    print(folder / f"{NAME}.zip")


if __name__ == "__main__":
    main()
