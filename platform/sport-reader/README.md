<!-- SPDX-License-Identifier: GPL-3.0-only -->
<!-- build and data contract of the Sport reader -->

# Sport reader

Each app with a Sport page installs its own copy of `nbt_sport` in its own folder. The copy is built with the app's
`reader/files.cpp`, which names the app's own want and reply files in `/fs/ram3` and the one lock that every reader
uses. The page launches its copy without arguments only when it needs a fallback for missing CDS readings.
It takes the same nonblocking process lock as `nbt_boost`. Only one reader can hold the lock, so two apps never
poll the MOST tunnel at the same time, and removing one app leaves the other's copy in place.
The lock may still be held by the other page's reader for a while after that page closed, so the page starts the
reader up to six times per visit, 6.5 s apart. After that it keeps using CDS until the next visit.

## Permission and replies

The focused page atomically replaces its want file every 150 ms while it needs any DME field.
Its exact format is `<monotonic_ms> 250 <mask>\n`, with unsigned decimal fields and one LF.
Use a positive timestamp and the sum of the bits below (1 to 15). These four bits are independent of
the five display bits. Torque comes from CDS. A mask of 5 requests RPM and coolant.
Remove the file on blur or when CDS supplies all fields.

| Bit | MEVD172 name | DID | Payload | Conversion | Accepted display range |
|---|---|---|---|---|---|
| 1 | INMOT | 4807 | unsigned BE16 | RPM = raw / 4 | 0 to 9000 RPM |
| 2 | IVKMH | 4AB1 | unsigned BE16 | km/h = raw / 128 | 0 to 400 km/h |
| 4 | ITKUM | 4300 | unsigned byte | °C = raw × 0.75 − 48 | −40 to 200 °C |
| 8 | ITOEL | 4402 | unsigned BE16 | °C = raw × 0.75 − 48 | −40 to 200 °C |

MOST opens after the first valid demand. The worker rereads the file immediately before each send.
Only fields in the current mask participate in rotation. Withdrawing a bit cancels any queued read for
that field, clears its recorded sample and discards an outstanding result. A missing file or an age
of 500 ms or more pauses reads and clears the output. Ten seconds without valid demand ends the process.
A malformed record, zero mask, owner mismatch or future timestamp ends it immediately.

The only DME operation is ReadDataByIdentifier (0x22), one request at a time to ECU 0x12 through
MOST 06/F0/050. The reader waits at least 250 ms after both the reply and the send return.
Four selected fields therefore update less often than once a second each. A pending response (0x78)
extends the deadline from two to five seconds from the send without another request. A refusal,
conflicting route, duplicate, malformed frame, implausible value or timeout ends the session.
The tunnel carries no transaction ID. An unambiguously different destination is ignored.

The reader atomically replaces its reply file after each accepted reply. Each pair gives callback time
in monotonic milliseconds and the rounded integer value. Half units round away from zero. A zero timestamp
means missing data. Clear stale fields individually, including after a crash. A missing record clears all four.

```text
S2 ms_rpm rpm ms_speed kmh ms_coolant coolant ms_oil oil
```

A final DME refusal leaves `S2 refused <request_ms> <bit>` on exit so the page skips that field until re-entry.

| Exit | Meaning |
|---|---|
| 0 | Idle exit, SIGINT or SIGTERM |
| 2 | Arguments supplied |
| 3 | MOST registration or link failure |
| 4 | Missing, changed or ambiguous registry entry |
| 5 | Rejected, unresolved or ambiguous exchange |
| 6 | Local I/O or clock error |
| 7 | Reader lock unavailable |

The first accepted sample per DID is logged once per process with DID, payload width, raw number,
rounded result and response time. Failures report the exit status and, where available, the DID,
failure category and negative response code. No complete frames or vehicle identifiers are logged.

## Offline checks

Run from the repository root with the QNX SDP and a C++11 host compiler.

```sh
out=build/boost-sport/reader-test
python -B platform/sport-reader/build.py --files apps/boost-sport/reader/files.cpp --out "$out"
python -B tools/check/check_rules.py platform/sport-reader
for test in test_reader_host test_masks_host; do
    g++ -std=c++11 -Wall -Wextra -Werror -I. -Iplatform/most-dsi \
        "platform/sport-reader/$test.cpp" -o "$out/$test"
    (cd "$out" && "./$test")
done
```

Performance builds its copy into `build/boost-sport/reader/nbt_sport`. The build accepts `--cluster PATH --car-libs ROOT`
to compare imports with a known client and check required symbols against extracted HU libraries.
The tests exercise the wire format, conversion, timing and error handling with synthetic inputs.
Actual ECU support for these four DIDs and the response layout on a particular firmware remain unverified.

## Notices

Based on myNBT-iD4-Apps by Kamil Bugla (Kammelleon), https://github.com/Kammelleon

The reader sources use GPL-3.0-only as described in [NOTICE.md](../../NOTICE.md).
The executable links the PolyForm Noncommercial 1.0.0 MOST/DSI client and is for noncommercial use.

Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
