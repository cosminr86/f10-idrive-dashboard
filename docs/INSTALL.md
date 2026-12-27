# Installing on the car

Read the warnings in the [README](../README.md) first.

**Ready-made package:** download the zip from [Releases](https://github.com/cosminr86/f10-idrive-dashboard/releases),
extract it and double-click **Start Dashboard Installer**. It has buttons for the steps below; you need neither Python
nor a build. "What you need", "Coding" and "After installing" apply all the same.

**From source:** build the app before you start ([BUILD.md](BUILD.md)) and use the commands below.

## What you need

- A BMW with the **NBT** head unit (iDrive 4) on which you already have **root SSH access**. This project does not root
  the head unit for you.
- An **ENET cable** between the laptop and the car's OBD port.
- A **battery charger / maintainer** on the car.
- Windows 10 or 11; from source also Python 3 and `pip install -r requirements.txt`.

## Coding (once)

iDrive loads no plugins unless `REMOTE_HMI` and `TERMINAL_UI` are enabled in the HU_NBT coding (E-Sys). Back up your
coding data (CAFD) before you change it.

For reference, in the variant table of HmiMain3D 003_009_004: `REMOTE_HMI` = block 3000, byte `0x6B`, mask `0x70`,
value 1; `TERMINAL_UI` = byte `0x6C`, bit 1. Other software versions may differ.

## Root password

The installer asks for it. To avoid typing it every time, you may put it on the first line of
`installer/password.txt` (plain text, no quotes). That file is ignored by git; keep it private.

## Install

Park the car, ignition on, charger connected, ENET cable plugged in. Double-click `installer\DASHBOARD.cmd`, or run:

```powershell
python installer\dashboard.py check
```

```powershell
python installer\dashboard.py install
```

`check` only reads: it verifies that the iDrive libraries on the car have every symbol the app needs (and says so when
their version differs from the one the app was tried on), that the reader
program finds `libc.so.3`, `libm.so.2` and `libcpp.so.4`, and that no other plugin uses the same id (233). `install`
repeats the check, takes a backup into `backups\`, asks you to type `YES`, copies the files (each one is read back and
compared) and activates the app last.

The head unit is expected at `169.254.199.99`, SSH port 22 or 31. Use `--ip`, `--port` and `--user` to change that.

## After installing

1. Restart iDrive ([below](#restart-idrive)). **Never use `shutdown`.**
2. Leave it on for at least **5 minutes**. If it is restarted during that time the app disables itself.
3. iDrive shows "Checking new apps for stability"; press OK.
4. Open **Vehicle information > Dashboard** (or the name you set in the editor).
5. **Check the reverse camera and the parking sensors (PDC) before you drive off.**

## Restart iDrive

With the car standing still, press **Restart iDrive** in the installer window, or run:

```powershell
python installer\dashboard.py restart
```

It sends a diagnostic reset (UDS `11 01`) to the head unit through the car's gateway, after you confirm. The screen, the
sound, the camera and the parking display are gone for about a minute. If it says nothing was restarted, or without a
laptop: hold the volume button for about 30 seconds until the screen goes dark.

A restart asked for this way is not counted against an app that has not proven itself yet. A restart with the volume
button in the first minutes after installing is.

## Status and logs

```powershell
python installer\dashboard.py status
```

It shows whether the app is installed and the last lines of the two logs, which live in RAM on the head unit and are
lost at a restart:

- `/fs/ram3/car-f10-page.log` (the page)
- `/fs/ram3/car-f10-reader.log` (the reader): `skip ...`, `status=... error=...` and every 30 s a `stats` line with the
  number of reads, the response times and the age of every value.

## Uninstall

```powershell
python installer\dashboard.py uninstall
```

If the app is loaded this takes two steps: the first run switches it off; restart iDrive, then run it again to remove
the files.

**Without a laptop:** an empty file named `disable_aacp.txt` on a USB stick in the car at start-up keeps the app from
loading.

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| No menu entry | the coding above is missing, or iDrive has not been restarted |
| `status` says DISABLED | a start did not end well; see the logs, then install again |
| The page opens empty | an image archive over 1,024,000 bytes is refused by iDrive; the build stops before that limit |
| Only dashes | no data yet. Tyre sensors transmit mostly while driving. Check the reader log for `skip` lines |
