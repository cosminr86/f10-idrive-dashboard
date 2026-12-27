# Layout editor

**With the ready-made package, v1.1.0 or later** (nothing to build):

1. In the installer window press **Open the editor**. It opens in your browser.
2. Drag the elements (or use the arrow keys: 1 px, 10 px with Shift). Snapping, guides, a grid and align/space buttons
   help with placement.
3. Press **Save layout.json** (it lands in Downloads).
4. Back in the installer press **Use a saved layout...** and choose the file. The pictures are drawn again, which takes
   up to a minute. If iDrive could not show the layout, the reason is said and the previous one is kept.
5. Press **Install**, then restart iDrive as after any install.

**Original layout** brings back the page as the package came.

**From source:** double-click `editor\EDITOR.cmd`, or run `python -B editor\editor.py` and open `editor\EDITOR.html`.
Save, then either use **Use a saved layout...** in `installer\launcher.pyw` after a build, or copy the file to
`apps\car-f10\panel\layout.json` and [build](BUILD.md) and [install](INSTALL.md) again.

The editor uses the same pictures and the same geometry as the app, so what you see is what the car draws.

What you can change:

- **Built-in pills** (tyres, temperatures, gear, battery, exhaust): value shown, digits, figure height, colour, pill on
  or off, background opacity, text and unit, text position, colour rules. "Original look" brings a pill back.
- **Values** from the list: the same properties. Entries marked "(not in the app yet)" can be placed in the editor but
  the build refuses them until the page and the reader support them.
- **Free texts**: size, colour, bold, angle, opacity. They are drawn into the car picture and cost no image.
- **Drawings** (G circle, DPF filter): position and delete. Their size and opacity sliders act on the preview only.
- **App name** in the iDrive menu (up to 24 characters).
- Named layouts kept in the browser, undo/redo, copy/paste, order and lock.

- **Right-hand drive**: mirrors the F10 left to right. The driver sits on the right and the nose points to the right,
  because the drawing shows the near side of the car: turned over, it would hang upside down. The elements move with it.
- **UK units**: switches the tyres, boost, oil pressure, distance and speed on the page between bar/km and psi/miles.

- **Another car** in the background, with its open doors and lights: [CARS.md](CARS.md).

The counter shows the images the page uses. iDrive draws only 60 per page: a value costs one per digit, plus one for
its pill. Saving is blocked above the limit.

Tick **split screen (690 px)** to see and arrange the split screen. The tyre pressures and the cabin temperature are
shown there by default; **show in split screen** adds or removes any other element.

Right-hand drive, psi, miles and the engine values other than the DPF ones need the ready-made package **v1.3.0 or later**
(or the current sources). The v1.2.0 package cannot show them: it refuses a layout with the new engine values, and it
silently leaves out psi and mile values and ignores right-hand drive. A UK layout is in `apps/car-f10/panel/`
(in the package: `app\apps\car-f10\panel\`): `layout.uk-520d-rhd.json`.
