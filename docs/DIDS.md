# Diagnostic identifiers

Everything here is **read only**. Values were established on one car (2014 F10 520d, N47, ZF 8HP) and may differ on
yours.

## Engine (DDE, address 0x12), table `D72N47A0`

| Value | DID | Formula | State |
|---|---|---|---|
| Soot mass | `44BE` | raw x 0.015259 g | verified on the car |
| DPF differential pressure | `44F8` | raw x 0.045777 - 1000 hPa | verified on the car |
| Distance since regeneration | `44BF` | raw / 1000 km | read on the car, not compared |
| Exhaust temperature before the DPF | `44EF` | raw x 0.031281 - 50 °C | read on the car, not compared (alternatives `4502`, `4510`) |

This DDE rejects a direct `22 <DID>` (NRC 0x31). The reader reads the way ISTA does, through the dynamic identifier
`F303` (`2C 03`, `2C 01`, `22 F303`), about 240 ms per value.

More engine values, used only when the layout shows them. The identifiers and formulas come from the `D72N47A0` table;
**none has been read on a car yet**, check them with the tool below. If the engine refuses one, only that value stays a
dash.

| Value | DID | Formula |
|---|---|---|
| DPF ash | `44BD` | raw x 0.015259 g |
| Engine speed | `5955` | raw / 2 rpm |
| Boost | `4841` - `4CF0` | intake manifold (raw x 0.091554 mbar) - ambient (raw x 0.030518 mbar) |
| Intake air, charge air temperature | `47ED`, `4843` | raw / 10 - 273 °C, raw / 100 - 100 °C |
| Rail pressure | `4748` | raw x 0.045777 bar |
| Road speed | `4C14` | raw x 0.004578 km/h |
| Engine torque | `48A5` | raw x 0.114443 - 2500 Nm |
| Air flow, accelerator pedal | `47DC`, `4236` | raw / 10 kg/h, raw x 0.012207 % |
| Oil pressure | `4B5E` | raw mbar |
| Fuel temperature | `4459` | raw / 100 - 50 °C |

**Turbo cool-down** is not read from the car. The page estimates it from engine speed and torque; it knows nothing of
what happened while the page was closed. It stays a dash until it has seen the engine pull, or has watched it for 90 s.
Treat it as a hint.

These identifiers come from `apps/car-f10/dpf-dids.cfg`, one line each: `name did first_byte bytes sign mul div add`. A DID of
`0000` means unknown and nothing is sent for it. Do not guess identifiers. Rebuild after changing the file.

## Gearbox (EGS, address 0x18), SGBD `GSB231`, UDS

| Value | Request | Formula | State |
|---|---|---|---|
| Oil temperature | `22 DA 12` | raw - 48 °C | verified with Tool32 |
| Gear | `22 DA 2E` | 0..9 as-is, plus `gear_map <raw> <P\|R\|N\|D>` in `dpf-dids.cfg` | run `python tools/verify_enet_dids.py --watch-gear 15` to verify P/R/N codes |

## Tyre pressure module (RDC, address 0x20), SGBD `RDCUDS`, UDS

| Value | Request | State |
|---|---|---|
| Pressure and temperature, one wheel per block | `22 DC D5` to `22 DC D8` | read with Tool32; pressure assumed absolute |

The page subtracts 1000 mbar (`atmosphere_mbar` in `apps/car-f10/page/car.hpp`) to match the head unit's own display.
If yours differs by 0.1 bar, adjust that constant.

The same reply holds each sensor's identifier. How to read it, and where other cars keep it:
[TYRE-SENSORS.md](TYRE-SENSORS.md). Extra identifiers for the reader go in
[`apps/car-f10/extra-ids.cfg`](../apps/car-f10/extra-ids.cfg), read when the app is built.

## Checking the values from a laptop

`python tools/verify_enet_dids.py` reads every value above over the ENET cable, without installing anything, and prints
it with its raw bytes. `--watch-gear 15` prints the gear codes while you move the selector (car parked, foot on the
brake); put them in `dpf-dids.cfg` as `gear_map` lines. Close the Dashboard page first: its reader uses the same dynamic
identifier. `--self-test` runs without a car.

## Finding identifiers on another engine

ISTA shows values but not identifiers; they travel unencrypted on the ENET cable while ISTA asks for a value, so a
Wireshark capture reveals them. Only read values: start no service functions. **A capture contains your VIN**, do not
share it.

The DPF thresholds (amber 35 g, red 45 g, regeneration when the exhaust is above 570 °C) are indicative only: BMW
publishes no limit for the N47.
