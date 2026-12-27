# F10 iDrive Dashboard

> [!CAUTION]
> ## ⚠️ WARNING: USE ENTIRELY AT YOUR OWN RISK ⚠️
>
> **This modifies your car's head unit. It can leave it unusable (black screen, no radio, no navigation, no reverse
> camera or parking sensor display) and may affect your warranty.**
>
> - Unofficial, experimental hobby project. **No warranty of any kind**; to the extent the law permits, the authors
>   accept **no liability** for any damage.
> - Developed for and tried on **one car only**: a 2014 BMW F10 520d (N47 diesel, ZF 8-speed automatic). On another
>   car or another software version **nobody has tested it**.
> - **Not** for NBT Evo, CIC, EntryNav or later iDrive generations.
> - Some values are not verified (see the table below). Never rely on them for safety or for a repair decision.
> - After installing, **check the reverse camera and the parking sensors (PDC) before you drive off**.
> - **Never operate it while driving.** Never use `shutdown` on the head unit.
>
> **If you do not accept all of this, do not install it.**

A car dashboard page for the **original BMW NBT head unit** (iDrive 4): a top view of an F10 with tyre pressures and
temperatures, open doors, lights, and engine, gearbox and DPF values that the stock menus do not show. It runs on the
head unit itself and appears under **Vehicle information > Dashboard**.

![The dashboard with sample values](docs/images/preview-doors.png)

*Preview made on a PC with sample values: full screen (top) and split screen (bottom).*

## What it shows

| Value | Where it comes from | State |
|---|---|---|
| Coolant and engine oil temperature, cabin temperature, battery charge | iDrive's own car data (CDS) | used on the car |
| Headlights and tail lights, open doors | iDrive's own car data (CDS) | the meaning of the values is assumed: anything above 0 is "on" / "open" |
| DPF soot mass, DPF differential pressure | engine control unit (DDE), read only | verified on the car against ISTA |
| Distance since the last regeneration, exhaust temperature before the DPF | engine control unit (DDE), read only | read on the car, not compared with ISTA |
| Gearbox oil temperature | gearbox control unit (EGS), read only | value verified with Tool32; reading it through the head unit not verified |
| Gear | gearbox control unit (EGS), read only | which number means which gear is not verified |
| Tyre pressure and temperature, per wheel | tyre pressure module (RDC), read only | read with Tool32; reading through the head unit not verified; 1 bar is subtracted assuming absolute pressure |

More engine values (boost, engine speed, torque, rail and oil pressure, speed and others), psi and miles can be placed
with the editor. They need release v1.3.0 or later, and none has been read on a car yet
([docs/DIDS.md](docs/DIDS.md)).

The layout-driven version in this repository has been tested on a PC and in an emulator. It has **not yet been driven in
a car**. Reports from other cars are welcome.

Behaviour:

- A value stays on screen with the last reading; a dash is shown only until the first one arrives. Doors and lights
  show the last state the car reported.
- The gear is read every second and goes before everything else; gearbox oil and DPF pressure every 3 s, exhaust
  temperature every 5 s, soot mass every 30 s, distance since regeneration every 60 s, tyres every 5 minutes (until a
  wheel has given its first value it is asked again after at most 30 s).
- In split screen the car, the tyre pressures and the cabin temperature are shown, plus what you add in the editor.

**Another car?** [How to read the tyre pressure sensor IDs](docs/TYRE-SENSORS.md) from different tyre and brake
control units, and [`extra-ids.cfg`](apps/car-f10/extra-ids.cfg), a list of extra identifiers read when the app is
built (the ready-made package has them from v1.2.0).

## Layout editor

Drag the values where you want them, add free texts, pick colours and thresholds. From v1.1.0 the ready-made package has the editor
in it: arrange, save, **Use a saved layout...**, **Install**. No build is needed. See [docs/EDITOR.md](docs/EDITOR.md).
From v1.2.0 it can also put [another car](docs/CARS.md) in the background, with its open doors and lights.
From v1.3.0 there is also right-hand drive, UK units and the split screen, and the installer has a **Restart iDrive** button.

## Getting started

Your NBT needs root SSH access and two coding options, and you need an ENET cable
([details](docs/INSTALL.md)). Then pick one:

- **Ready-made (Windows, nothing to install):** download `F10-Dashboard-<version>-windows-x64.zip` from
  [Releases](https://github.com/cosminr86/f10-idrive-dashboard/releases), extract it, double-click
  **Start Dashboard Installer** and follow `README-FIRST.txt`. From v1.1.0 it includes the layout editor.
- **From source:** [build](docs/BUILD.md) the app (you need the QNX SDP 6.5.0 and two libraries from your own head
  unit), then [install](docs/INSTALL.md) it. You only need this to change the code.

Tests run on any PC with Python, without BMW files:

```powershell
python -m pip install -r requirements.txt
```

```powershell
python tests\run_tests.py
```

(The installer test needs a POSIX shell, on Windows the one that comes with Git.)

## Safety

- The app only **reads** values (UDS `0x22`). On the engine control unit it also defines and clears a temporary
  dynamic identifier (`0x2C`), the way ISTA reads. It writes no data, flashes nothing, clears no faults and starts no
  functions.
- The installer writes to one folder on the head unit, `/var/opt/hmi/data/rw/Plugins/CarF10/`, after checking the car
  and taking a backup. A startup guard disables the app if iDrive does not come up cleanly with it.
- **Never run `shutdown` on the head unit.** It can stay stuck until the battery is disconnected. To restart, use
  **Restart iDrive** in the installer (a diagnostic reset, [docs/INSTALL.md](docs/INSTALL.md#restart-idrive)) or hold the
  volume button for about 30 seconds.
- Diagnostic captures (ISTA, Wireshark) contain your VIN. Do not attach them to issues.

## Repository layout

| Folder | Contents |
|---|---|
| `apps/car-f10/` | the app: page (C++), diagnostic reader `nbt_sport` (C++), picture and layout generator (Python) |
| `platform/`, `tools/build/` | the shared iDrive page code and build tools from myNBT-iD4-Apps |
| `installer/` | install, check, backup, status and uninstall over ENET |
| `editor/` | the layout editor |
| `tools/preview.py` | renders the screens on a PC |
| `tests/` | PC tests |

## Credits

Based on **myNBT-iD4-Apps** by Kamil Bugla (Kammelleon), <https://github.com/Kammelleon>. The diagnostic reader uses the
MOST client of **NBT-AAD** by nanaisu, <https://github.com/Sq00ky/Supra-iDrive6-Android-Auto>. Text is drawn with Saira
Condensed by The Saira Project Authors. The car pictures were generated with AI image tools. Full notices and the list
of changes to upstream files are in [NOTICE.md](NOTICE.md).

## License

Mostly **GPL-3.0-only**; the MOST client is under **PolyForm Noncommercial 1.0.0**, so the reader, and therefore the
app as a whole, may only be used for **noncommercial purposes**. See [LICENSE.md](LICENSE.md).

BMW and iDrive are trademarks of BMW AG. This project is not affiliated with or endorsed by BMW AG.
