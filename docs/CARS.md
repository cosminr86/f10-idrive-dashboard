# Another car in the background

The editor can draw the values on your own car instead of the F10 the project comes with, with its open doors and
lights. Nothing was tried on a car with such a picture yet: it was checked on a PC, with an invented test car.

## The pictures

All of them:

- the car seen **straight from above** (no perspective), **nose to the left**, **driver's side at the bottom**;
- **transparent background** (PNG, WebP) or **pure black** (PNG, JPEG). White or grey backgrounds are refused;
- **1344 x 756 pixels** or larger (16:9), **all the same size and framing**;
- the whole car with its mirrors, filling about 95 % of the width, with free room above and below (at least 10 % of the
  height each) for the open doors;
- light lines or a light car read best: the page behind it is almost black.

| # | Picture | What differs from picture 1 | Needed |
|---|---|---|---|
| 1 | `car.png` | nothing: all doors shut, lights off | **yes** |
| 2 | `car-lights-on.png` | head lights and tail lights on (beams and red glow may reach past the car) | no |
| 3 | `car-door-driver.png` | only the front door on the bottom side open (the driver's with left-hand drive) | no |
| 4 | `car-door-passenger.png` | only the front door on the top side open (the driver's with right-hand drive) | no |
| 5 | `car-door-rear-left.png` | only the rear door on the bottom side open | no |
| 6 | `car-door-rear-right.png` | only the rear door on the top side open | no |

Doors are hinged at the front, swing outwards (about 20 to 30 degrees) and must stay inside the picture. Bonnet and
boot pictures are not needed: the app does not show them.

## Open doors and lights: two ways

**From your pictures (3 to 6).** The editor compares each one with picture 1 on the door's side of the car: lines that
disappeared are covered with the colour of the page, lines that appeared are drawn. A second picture that is a few
pixels off (up to about 30, or 2 % in size) is lined up by itself. It cannot repair a picture that was redrawn: if you
see smears around a door, remove that picture.

**Drawn for you (no picture).** Each door has two points, the hinge and the end, on the outer edge of the car. The
editor takes the strip of the car between them, turns it around the hinge and gives it a red edge. The slider sets how
far it opens. Lights without picture 2 are drawn the same way from four lamp points.

The two can be mixed door by door.

## In the editor

1. Press **Another car...** and choose picture 1. The car is scaled and placed like the F10.
2. Choose the other pictures, if you have them.
3. Tick **adjust points** and drag: blue to the four wheels and the middle of the cabin (split screen puts the tyre and
   cabin values there), orange to the hinge and end of each door, yellow to the lamps.
4. **show doors open** and **show lights on** show what the car will draw, so values are not placed under a door.
5. Arrange the values and press **Save layout.json**. The pictures travel inside that file.
6. In the installer press **Use a saved layout...**, then **Install**.

**Back to the F10** removes your car from the layout. Other cars need the ready-made package **v1.2.0 or later** (or the
current sources): the v1.1.0 package keeps drawing the F10 without saying anything.

## Making the pictures with an image generator

For picture 1, for example:

> Top-down orthographic view of a *[make, model, year]* seen straight from above, transparent technical line drawing
> with thin white-blue lines, nose pointing left, steering wheel on the lower side, centred, the whole car with mirrors
> filling 95 % of the width, plain black background, 16:9, no text, no shadow.

For the others, give it picture 1 back and ask for one change at a time:

> Keep this picture exactly as it is, same size, same position, every line unchanged. Change only one thing: *open the
> front door on the lower side by 25 degrees, hinged at the front.*

(or *turn on the head lights and tail lights*, *open the rear door on the upper side*, ...). Generators often redraw
more than asked; check the preview, and leave out a picture that does not come out clean.

Use pictures you are allowed to use.

## Limits

- The "driver's door" the car reports is drawn at the bottom, or at the top when **Right-hand drive** is chosen.
- The other car changes the picture only. Which values can be read depends on the car's modules, not on the picture
  (see [DIDS.md](DIDS.md) and [TYRE-SENSORS.md](TYRE-SENSORS.md)); the app was tried on one F10 only.
