<!-- SPDX-License-Identifier: GPL-3.0-only -->
<!-- building a Classic iDrive app with one Sport screen -->
# Sport page

Use `apps/acceleration-timer` as a small example. Build `page/entry.cpp` with this folder's
`page.cpp`, `visit.cpp`, `subscriptions.cpp` and `tick.cpp`. Export `pluginAppInfo` with
`sport_page::create<YourScreen>` and `sport_page::destroy`. Give the app its own manifest, connector id,
library, install directory, `page/template.xml` and text and image archives. Keep state 10, focus event 20
and refresh action 21. Define `sport_page::files` with `SPORT_PAGE_FILES` and the app's `ram_files.h`
(want, DID, loaded, page log and reader log). For the packaged `nbt_sport` reader define `sport::files`
in `reader/files.cpp` with matching paths, a DID temporary file and the common lock. DME fallback defaults off.

## Screen

Derive a default-constructible class from `sport_page::Screen` in `screen.hpp`. The page owns one instance.
Return a contiguous model range with `first()` and `count()`. Fill every slot of `ids` in model order.
`blank(ids)` must reproduce the installed defaults before entry and on faults. Each 150 ms tick calls
`expire(now_ms)` then `select(data, ids)`. Check `data.valid` before using a reading.
`readings()` returns a mask of `SPORT_RPM`, `SPORT_KMH`, `SPORT_NM`, `SPORT_COOLANT` and `SPORT_OIL`
(default `SPORT_ALL`, zero for none). Either temperature selects one shared property.
`speed(stamp_ms, kmh, valid)` gets individual speed samples. Reserve `timing() == true` for timers
(300 ms quiet speed polling and extended blank retries).

Return the path of a short program from `program()` to have the page start it once per visit, after the first panel.
Its messages go to the reader log. Name it under `programs` in `sportPaths`, so Apps Manager checks and installs it.

Return pointers to stable `Feed` entries from `feed(i)`, starting at zero and ending at null or eight entries.
Use distinct additional property names. For example, `{"sensors.fuel", 700, 900, true}` requests 700 ms
notifications, a GET after 900 ms of quiet and first-text logging. Subscriptions start on a live tick at least
3 s after creation and stay registered. A 5 s GET timeout pauses polling until a callback, refresh or re-entry.
The first ambiguous reply after timeout or blur with a pending GET only settles the request.

Clear feed state in `enter()` on each visit. In `deliver(i, text, stamp_ms)`, store values and monotonic
timestamps under the page lock. Text lasts only for the call and is null for incomplete or non-ASCII input
(159 characters maximum). Invalidate bad or expired values. Include `platform/sport-page/value.hpp` and use
`sport_page::cds::thousandths(text, "fuel", "range", value)` or pass `"odometer", 0` for a scalar.
Success sets an `int64_t` from up to six decimals, rounding ties away from zero. Failure leaves it unchanged.
Once per load the page logs each opted-in feed's first complete text (up to 120 characters) and reports
each feed silent at the end of a visit lasting at least 10 s without a delivery.

## Images and startup

In `panel/layout.py`, use `Panel.add` for installed PNG ids and `Panel.place` for model ids, initial images
and positions inside 1024 by 374. `ImageSet<first, last>` and `copy` map the chosen archive ids to slots.
Only changed ids go to `updateModel`. Classic draws the first 60 images of a page and leaves out the rest, also
when some are outside the screen. `tools/build/idrive_page.py` requires that, XML under 100,000 bytes, at most
240 components and 240 models, and an image ZIP under 900,000 bytes.

iDrive's split screen leaves the left 690 pixels. After `Panel.split = True`, `place` adds images for that layout
only and `move` gives an image of the full layout its place there. What has no place in a layout is hidden in it.
iDrive switches between both by itself, so the page's code updates all images and knows nothing about it.

Install with `armed`. USB disable markers or `disabled` block startup. A same-boot reload, an unproven
`attempt` or interrupted first display (`active` without `displayed`) disables the app on the next load.
While an app without `proven` runs its first two minutes, `platform/idrive/notice.hpp` asks the driver in an iDrive
popup to leave the head unit on. Several new apps share one popup. `tools/build/first_start_notice.py` adds it to
every page's description and takes the ids 6 to 9 and 11 to 18.

The page proves startup after 120 s (`proven`) and first display after 20 s of stable drawing (`displayed`).
A clean early exit from the page clears the display attempt. Proofs belong to the installed library.

Run `tools/test/run_host_tests.sh`, each app's `build.py`, `panel/test_panel.py` and `installer/stage.js`,
then `node tools/test/sport_package.js both`, `npm test`, `python -B tools/check/check_rules.py` and
`python -B tools/check/check_rules.py platform/sport-page`. Verify simulated CDS updates in Classic QEMU.
