# Layout editor

Double-click `editor\EDITOR.cmd`, or run `python -B editor\editor.py` and open `editor\EDITOR.html` in a browser. It
uses the same pictures and the same geometry as the app, so what you see is what the car draws.

1. Drag the elements (or use the arrow keys: 1 px, 10 px with Shift). Snapping, guides, a grid and align/space buttons
   help with placement.
2. Press **Save layout.json**.
3. Copy the file to `apps\car-f10\panel\layout.json`, [build](BUILD.md) and [install](INSTALL.md) again.

What you can change:

- **Built-in pills** (tyres, temperatures, gear, battery, exhaust): value shown, digits, figure height, colour, pill on
  or off, background opacity, text and unit, text position, colour rules. "Original look" brings a pill back.
- **Values** from the list: the same properties. Entries marked "(not in the app yet)" can be placed in the editor but
  the build refuses them until the page and the reader support them.
- **Free texts**: size, colour, bold, angle, opacity. They are drawn into the car picture and cost no image.
- **Drawings** (G circle, DPF filter): position and delete. Their size and opacity sliders act on the preview only.
- **App name** in the iDrive menu (up to 24 characters).
- Named layouts kept in the browser, undo/redo, copy/paste, order and lock.

The counter shows the images the page uses. iDrive draws only 60 per page: a value costs one per digit, plus one for
its pill. Saving is blocked above the limit.

Positions are saved for the full screen (1024 x 374). The split screen is arranged automatically.
