# SPDX-License-Identifier: GPL-3.0-only
"""Make the ready-to-use Windows zip of a release: the built app, the installer window, the layout editor and a copy of
Python, so that the person installing needs neither Python nor QNX.

usage: python tools/package_release.py VERSION [--build build/car-f10]

Run it after apps/car-f10/build.py, with a Windows Python that has tkinter, paramiko and Pillow: that Python and those
packages are what goes into the zip. The sources must be committed, because the zip names the commit it was made from.
"""
import argparse
import importlib.metadata
import shutil
import subprocess
import sys
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "installer"))
sys.dont_write_bytecode = True
from dashboard import FILES  # noqa: E402

REPOSITORY = "https://github.com/cosminr86/f10-idrive-dashboard"
NAME = "F10-Dashboard"
# paramiko and what it needs, and Pillow for the layout
PACKAGES = ("paramiko", "cryptography", "bcrypt", "pynacl", "cffi", "pycparser", "pillow")
# what the installer and the editor need of this repository; app/ keeps the same folders
APP = ("installer/launcher.pyw", "installer/dashboard.py", "installer/layouts.py", "installer/headunit_restart.py",
       "installer/tested-libs.txt",
       "editor/editor.py", "editor/editor.template.html", "editor/car.js",
       "apps/car-f10/make_layout.py", "apps/car-f10/page/models.hpp", "apps/car-f10/page/template.xml",
       "apps/car-f10/panel/*.py", "apps/car-f10/panel/*.json", "apps/car-f10/panel/*.png",
       "platform/sport-page/panel/*.py", "platform/sport-page/panel/fonts/*",
       "tools/build/idrive_page.py", "tools/build/first_start_notice.py", "tools/build/split_screen.py",
       "tools/build/elf_symbols.py", "tools/build/qnx_toolchain.py")
# parts of Python's library the window and the installer never use
SKIP = {"__pycache__", "site-packages", "test", "tests", "idlelib", "turtledemo", "ensurepip", "venv", "pydoc_data"}
LICENSES = ("NOTICE.md", "LICENSE.md", "LICENSE-GPL-3.0.txt", "LICENSE-PolyForm-Noncommercial-1.0.0.md")

START = '@echo off\r\nstart "" "%~dp0runtime\\pythonw.exe" "%~dp0app\\installer\\launcher.pyw"\r\n'

READ_ME = """F10 iDrive Dashboard {version} - read this first
=================================================

Unofficial hobby project. Installing it modifies your head unit and can leave it unusable: you do it at your own risk.
It was tried on ONE car: a 2014 BMW F10 520d (N47, ZF 8-speed automatic). Not for NBT Evo, CIC or later iDrive.
Right-hand drive, psi/miles and the engine values added in v1.3.0 have not been tried in any car.
Free for noncommercial use only.

You need
  - a BMW with the NBT head unit on which you ALREADY have root SSH access (this program does not root it);
  - REMOTE_HMI and TERMINAL_UI enabled in the HU_NBT coding (E-Sys; back up the coding first);
  - an ENET cable and a battery charger on the car;
  - a 64-bit Windows 10 or 11 laptop. Nothing else to install.

Steps
  1. Extract the whole zip into a normal folder (not inside the zip viewer).
  2. Double-click "Start Dashboard Installer". Windows may warn that the file comes from the internet and is unsigned.
  3. Type the root password, press "1. Check the car". It only reads. Do not install if it reports a problem.
  4. Tick the risk box, press "2. Install". It checks, saves a backup into the folder "backups", then asks you.
  5. Restart iDrive: press "Restart iDrive" (car standing still), or hold the volume button about 30 seconds until the
     screen goes dark. Never use "shutdown".
  6. Leave it on for at least 5 minutes without restarting, or the app switches itself off.
  7. Press OK on "Checking new apps for stability", then open Vehicle information > Dashboard.
  8. CHECK THE REVERSE CAMERA AND THE PARKING SENSORS before you drive off.

Your own layout (optional)
  1. Press "Open the editor", arrange the page in the browser and press "Save layout.json" there.
  2. Press "Use a saved layout..." and choose that file (usually in Downloads). It takes up to a minute.
  3. Press "2. Install" and restart iDrive as above.
  "Original layout" brings back the page as it came.
  In the editor, "Another car..." puts your own car in the background; which pictures it needs:
  {repository}/blob/{version}/docs/CARS.md

Remove it
  Press "Uninstall", restart iDrive, press "Uninstall" again.
  Without a laptop: an empty file named disable_aacp.txt on a USB stick in the car at start-up keeps the app from loading.

Problems: {repository}/blob/main/docs/INSTALL.md
Keep the "backups" folder private.
"""


def git(*arguments):
    return subprocess.run(["git", *arguments], cwd=ROOT, capture_output=True, text=True, check=True).stdout.strip()


def tree(source, target):
    shutil.copytree(source, target, ignore=lambda folder, names: [n for n in names if n in SKIP or n.endswith(".pyc")])


def runtime(target):
    """a private copy of the Python that runs this script, with only the packages the installer needs"""
    base = Path(sys.base_prefix)
    target.mkdir()
    for pattern in ("python.exe", "pythonw.exe", "python*.dll", "vcruntime*.dll", "LICENSE.txt"):
        for path in base.glob(pattern):
            shutil.copy2(path, target / path.name)
    for path in base.glob("abi3t-compat/*.dll"):   # Python 3.15: some compiled packages import python3t.dll
        shutil.copy2(path, target / path.name)
    (target / "DLLs").mkdir()
    for path in (base / "DLLs").iterdir():
        if path.suffix in (".pyd", ".dll") and not path.name.startswith(("_test", "_ctypes_test", "xxlimited")):
            shutil.copy2(path, target / "DLLs" / path.name)
    tree(base / "Lib", target / "Lib")
    if (base / "tcl").is_dir():
        tree(base / "tcl", target / "tcl")
    packages = target / "Lib/site-packages"
    packages.mkdir()
    for name in PACKAGES:
        distribution = importlib.metadata.distribution(name)
        tops = sorted({file.parts[0] for file in distribution.files if file.parts[0] != ".."})
        for top in tops:
            source = Path(distribution.locate_file(top))
            if source.is_dir():
                if not (packages / top).exists():
                    tree(source, packages / top)
            elif source.is_file():
                shutil.copy2(source, packages / top)
    # only these folders are searched: nothing from the user's own Python gets in
    version = f"python{sys.version_info.major}{sys.version_info.minor}"
    (target / f"{version}._pth").write_text("DLLs\nLib\nLib\\site-packages\n", encoding="ascii")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("version", help="for example v1.0.0")
    parser.add_argument("--build", type=Path, default=ROOT / "build/car-f10", help="the output of apps/car-f10/build.py")
    args = parser.parse_args()
    payload, symbols = args.build / "page/payload", args.build / "reader/symbols.txt"
    wanted = [payload / name for name in FILES + ["symbols.txt"]] + [symbols]
    missing = [str(path) for path in wanted if not path.is_file()]
    if missing:
        sys.exit("Build the app first, missing:\n  " + "\n  ".join(missing))

    out = ROOT / "build/release"
    folder = out / f"{NAME}-{args.version}"
    if folder.exists():
        shutil.rmtree(folder)
    app = folder / "app"
    for pattern in APP:
        found = [path for path in sorted(ROOT.glob(pattern)) if path.is_file()]
        if not found:
            sys.exit(f"Missing in the sources: {pattern}")
        for path in found:
            target = app / path.relative_to(ROOT)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, target)
    shutil.copy2(ROOT / "apps/car-f10/panel/layout.json", app / "apps/car-f10/panel/layout.default.json")
    (app / "payload").mkdir()
    for name in FILES + ["symbols.txt"]:
        shutil.copy2(payload / name, app / "payload" / name)
    shutil.copy2(symbols, app / "payload/reader-symbols.txt")
    for name in LICENSES:
        shutil.copy2(ROOT / name, folder / name)
    shutil.copy2(ROOT / "platform/sport-page/panel/fonts/OFL.txt", folder / "LICENSE-SairaCondensed-OFL.txt")
    (folder / "Start Dashboard Installer.cmd").write_bytes(START.encode("ascii"))
    (folder / "README-FIRST.txt").write_text(READ_ME.format(version=args.version, repository=REPOSITORY),
                                             encoding="utf-8", newline="\r\n")
    dirty = git("status", "--porcelain")
    (folder / "SOURCE.txt").write_text(
        f"Source code of this package: {REPOSITORY}/tree/{args.version}\n"
        f"Commit: {git('rev-parse', 'HEAD')}{' (with uncommitted changes: TEST PACKAGE)' if dirty else ''}\n"
        "The app is built from those sources with the QNX SDP 6.5.0; no BMW or QNX software is included.\n"
        "runtime/ is Python (PSF license, runtime/LICENSE.txt) with paramiko (LGPL-2.1), cryptography, bcrypt,\n"
        "PyNaCl, cffi, pycparser and Pillow; their licenses are in runtime/Lib/site-packages/*.dist-info.\n",
        encoding="utf-8", newline="\r\n")
    runtime(folder / "runtime")

    archive = out / f"{NAME}-{args.version}-windows-x64.zip"
    with ZipFile(archive, "w", ZIP_DEFLATED, compresslevel=9) as z:
        for path in sorted(folder.rglob("*")):
            if path.is_file():
                z.write(path, path.relative_to(out).as_posix())
    print(f"{archive}  ({archive.stat().st_size / 1e6:.1f} MB)")
    if dirty:
        print("The sources have uncommitted changes: commit them and run this again before publishing the zip.")


if __name__ == "__main__":
    main()
