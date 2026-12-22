# Reading the tyre pressure sensor IDs

Each wheel sensor has its own 4 byte identifier. The car keeps it next to the pressure and the temperature of that
wheel, and you can read it with BMW's diagnostic tool Tool32 over an ENET cable, ignition on. Which control unit and
which request depends on the car.

**Read only.** Use the identification and `STATUS_*` reads below. Do not run `STEUERN_*` jobs: they write to the car
(for example `STEUERN_RADELEKTRONIK_VORGEBEN` assigns a sensor to a wheel).

What was tried on a car: only the `RDCUDS` requests `22 DCD5` to `22 DCD8`, on one 2014 F10 520d. **Everything else on
this page comes from the description files of one BMW diagnostic installation and has not been tried.** Newer or older
installations may list more or different modules.

## 1. Find which module your car has

In Tool32 load the group file `G_RDC` (tyre module, address `0x20`) and run `IDENT`: the description file that fits the
unit is picked and named. If there is no tyre module, do the same with `G_DSC` (brake control unit, address `0x29`). On
the UDS units the number that decides is the answer to `22 F150`.

A car with indirect tyre monitoring (it warns, but shows no pressure per wheel) has no wheel sensors, so there is no
identifier to read.

## 2. Read it

### Modules with UDS (F series and later)

| Description file | Address | Listed for | Read (job `STATUS_LESEN`, argument) | Request |
|---|---|---|---|---|
| `RDCUDS` | `0x20` | F25; also fitted to the F10 tried here | `ARG;STATUS_MESSDATENBLOCK_GEN3_1` to `_4` | `22 DCD5` to `22 DCD8` |
| `RDC_01`, `RDC_03` | `0x20` | F01, F03 | `ARG;STATUS_MESSDATENBLOCK1_LESEN` to `4` | `22 DCC1` to `22 DCC4` |
| `DSC_10`, `DSC_25` | `0x29` | F10, F20, F25, M3, M5 | `ARG;RDC_MESSDATENBLOCK_1` to `_4` | `22 DC98` to `22 DC9B` |
| `DSC_I1` | `0x29` | I01, I12, F56 | `ARG;RDC_MESSDATENBLOCK_1` to `_4` | `22 DC98` to `22 DC9B` |
| `DSC_G11`, `DSC_G20`, `DSC_G30N`, `IB_G05`, `IB_G2X` | `0x29` | G05, G11, G20, G26, G30 | `ARG;RDC_MESSDATENBLOCK_1` to `_4` | `22 DC98` to `22 DC9B` |

The identifier is the result `STAT_RE_IDENTIFIER` (`STAT_RE_IDENTIFIER_WERT` on the G series files).

### Older modules (KWP2000, E series)

| Description file | Listed for | Job | Result |
|---|---|---|---|
| `RDCKWP` | E90 | `STATUS_MESSDATENBLOCK_GEN3_1` to `_4` | `STAT_RE_IDENTIFIER` |
| `RDC_60`, `RDC_CAN`, `RDC_E65` | E6x, E7x, E8x, E9x, RR, R55, R56, R60 | `STATUS_MESSDATEN_BLOCK1_LESEN` to `4` | `STAT_RE_IDENTIFIER` |
| `rdc_kbus` | E83, E85, R52 | `STATUS_MESSDATEN_BLOCK1_LESEN` to `4` | `STAT_RE_IDENTIFIER` |
| `RDC` | oldest module | `RE_TELEGRAMM_LESEN`, argument: wheel number | `STAT_RADID` |

The dashboard does not read these.

## 3. What comes back

A block is **not** a fixed wheel: block 1 may be any of the four. Use the position in the reply
(`STAT_RAD_POSITION_NR`: 0 front left, 1 front right, 2 rear left, 3 rear right).

The raw reply of `RDCUDS`, after `62 DC Dx`:

| Byte | Content |
|---|---|
| 0 to 3 | sensor identifier |
| 4 | wheel position |
| 5, 6 | last pressure, mbar (absolute, as far as seen) |
| 7 | last temperature, °C (signed) |
| 8, 9 | target pressure, mbar |
| 10, 11 | telegrams received |
| 12 | reception, % |

The first eight bytes are the same for `RDC_01`, `RDC_03`, `DSC_10`, `DSC_25` and `DSC_I1`. On the G series files the
temperature is unsigned with an offset (raw - 50).

If Tool32 shows the identifier as a decimal number, this turns it into the hexadecimal form sensor tools usually ask
for (PowerShell):

```powershell
'{0:X8}' -f 2864434177   # AABBCC01
```

Sensors send mostly while the wheel turns. A block that is empty or old after the car stood for a while fills in after a
short drive.

## Using another module with the dashboard

[`apps/car-f10/extra-ids.cfg`](../apps/car-f10/extra-ids.cfg) holds identifiers to try when the built-in one is not
known to the car. It is read **when the app is built** (see [BUILD.md](BUILD.md)); the ready-made package comes with the
list of this repository from release v1.2.0 (to change the list you have to build). One line per value:

```
# name address identifier
tyre0 20 DCC1
```

It already lists `RDC_01`/`RDC_03` and the `DSC` requests above. The reader tries them in the order of the file, only
while a value has never arrived, when the unit answers "unknown identifier" or the head unit refuses the request. It
only ever sends reads (service `0x22`).

Limits: not tried on any car other than the built-in case; if nothing at all answers at an address, the reader restarts
and starts again from the built-in identifier; the layout of the reply must be the one in the table above.
