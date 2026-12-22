# Building

No binaries are distributed: you build the app yourself, against the libraries of your own head unit.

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
table the page follows (`apps/car-f10/page/plan.hpp`) and packs the result into `build/car-f10/page/`. The installer
takes the files from `build/car-f10/page/payload/`.

## Limits the build enforces

- at most 60 images on a page (iDrive draws no more);
- the image archive under 1,024,000 bytes (`HmiMain3D` refuses larger resource files);
- the page description under 100,000 bytes.

## Tests and preview

```powershell
python tests\run_tests.py
```

`tools/preview.py` renders the full and split screens to a PNG. Its third argument sets which picture each model shows;
`tests/scene_car_page.cpp` prints such a list for sample readings:

```powershell
python -m ziglang c++ -std=c++11 -include tests\host-stub.h -I . -I tests tests\scene_car_page.cpp -o scene.exe
```

```powershell
python -B tools\preview.py car-f10 preview.png (.\scene.exe doors)
```
