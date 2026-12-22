# Building

You only need this to change the code of the app. To just install it, or to use your own layout, use the ready-made package
from [Releases](https://github.com/cosminr86/f10-idrive-dashboard/releases).

## Requirements

- Windows 10 or 11.
- Python 3 with the packages in `requirements.txt`: `pip install -r requirements.txt`.
- **QNX Software Development Platform 6.5.0** with its license, installed in `C:\QNX650` (or point the
  `NBT_QNX650` environment variable to it). You have to obtain it under its own license; it is not part of this project.
- `libAppFramework.A.so` and `libCoreFramework.A.so` from your head unit (`/opt/hmi/lib`). They are BMW's: keep them
  to yourself and never commit them.

## Get the two libraries

With the ENET cable connected, the installer's backup copies them from the car (it only reads):

```powershell
python installer\dashboard.py backup
```

Copy both files from the new `backups\<date>\` folder into `local\hmi-libs\` (ignored by git).

## Build

```powershell
python -B apps\car-f10\build.py
```

To take the libraries from another folder, add `--fw <folder>`.

This compiles the page library and the reader, draws every picture from `apps/car-f10/panel/layout.json`, writes the
table the page follows (`plan.cfg`, read by the page library when iDrive loads it) and packs the result into
`build/car-f10/page/`. The installer takes the files from `build/car-f10/page/payload/`.

The build also reads `apps/car-f10/extra-ids.cfg`: identifiers the reader tries when the built-in one is not known
to the car ([TYRE-SENSORS.md](TYRE-SENSORS.md)).

What follows the layout can be made again without QNX (`apps/car-f10/make_layout.py`, Python with Pillow); that is what
**Use a saved layout...** in the installer window does.

## Making the ready-made package

After a build, with the sources committed:

```powershell
python -B tools\package_release.py v1.0.0
```

It writes `build\release\F10-Dashboard-v1.0.0-windows-x64.zip`: the built app, the installer window, the layout editor
and a copy of the Python that ran the script (with tkinter, paramiko and Pillow). Publish it on a release whose tag is the commit it was made
from. The reader inside is for noncommercial use only ([LICENSE.md](../LICENSE.md)).

## Limits the build enforces

- at most 60 images on a page (iDrive draws no more);
- the image archive under 1,024,000 bytes (`HmiMain3D` refuses larger resource files);
- the page description under 100,000 bytes.

## Tests and preview

```powershell
python tests\run_tests.py
```

`tools/preview.py` renders the full and split screens to a PNG. Its third argument sets which picture each model shows;
`tests/scene_car_page.cpp` prints such a list for sample readings. It reads the plan of the layout from
`build/car-f10/page/payload/plan.cfg`, so build first, or make just that:

```powershell
python -B apps\car-f10\make_layout.py --out build\car-f10\page\payload
```

```powershell
python -m ziglang c++ -std=c++11 -include tests\host-stub.h -I . -I tests tests\scene_car_page.cpp -o scene.exe
```

```powershell
python -B tools\preview.py car-f10 preview.png (.\scene.exe doors)
```
