# SPDX-License-Identifier: GPL-3.0-only
# build the car page (drive and engine screens) and this app's copy of the QNX reader
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
import sys

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUT = ROOT / "build/car-f10"
sys.path.insert(0, str(HERE))
import make_layout   # also puts the folders of the other build helpers on the path
import qnx_toolchain as qnx
from idrive_page import build_library, write_symbols

NAME = make_layout.NAME
PROGRAMS = ("nbt_sport",)


def page(args, stage):
    shared = ROOT / "platform/sport-page"
    units = ("page.cpp", "visit.cpp", "subscriptions.cpp", "tick.cpp")
    sources = [HERE / "page/entry.cpp", *(shared / f for f in units)]
    library = stage / f"lib{NAME}.so"
    nm, providers = build_library(args, library, sources)
    write_symbols(library, nm, providers, stage / "symbols.txt")
    make_layout.make(stage)   # everything that follows the layout of the editor
    shutil.copyfile(HERE / f"page/{NAME}.manifest", stage / f"{NAME}.manifest")
    shutil.copyfile(HERE / "dpf-dids.cfg", stage / "dpf-dids.cfg")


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
