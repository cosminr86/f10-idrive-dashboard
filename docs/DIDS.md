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

These four come from `apps/car-f10/dpf-dids.cfg`, one line each: `name did first_byte bytes sign mul div add`. A DID of
`0000` means unknown and nothing is sent for it. Do not guess identifiers. Rebuild after changing the file.

## Gearbox (EGS, address 0x18), SGBD `GSB231`, UDS

| Value | Request | Formula | State |
|---|---|---|---|
| Oil temperature | `22 DA 12` | raw - 48 °C | verified with Tool32 |
| Gear | `22 DA 2E` | shown as is when 0 to 9 | mapping to gears not verified |

## Tyre pressure module (RDC, address 0x20), SGBD `RDCUDS`, UDS

| Value | Request | State |
|---|---|---|
| Pressure and temperature, one wheel per block | `22 DC D5` to `22 DC D8` | read with Tool32; pressure assumed absolute |

The page subtracts 1000 mbar (`atmosphere_mbar` in `apps/car-f10/page/car.hpp`) to match the head unit's own display.
If yours differs by 0.1 bar, adjust that constant.

The same reply holds each sensor's identifier. How to read it, and where other cars keep it:
[TYRE-SENSORS.md](TYRE-SENSORS.md). Extra identifiers for the reader go in
[`apps/car-f10/extra-ids.cfg`](../apps/car-f10/extra-ids.cfg), read when the app is built.

## Finding identifiers on another engine

ISTA shows values but not identifiers; they travel unencrypted on the ENET cable while ISTA asks for a value, so a
Wireshark capture reveals them. Only read values: start no service functions. **A capture contains your VIN**, do not
share it.

The DPF thresholds (amber 35 g, red 45 g, regeneration when the exhaust is above 570 °C) are indicative only: BMW
publishes no limit for the N47.
