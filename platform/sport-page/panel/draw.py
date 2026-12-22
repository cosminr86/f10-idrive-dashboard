# SPDX-License-Identifier: GPL-3.0-only
# rasterize the captions, marks, tracks and Saira Condensed numerals that sit on iDrive's own background
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

WHITE, GRAY, SCALE = "#f2f4f7", "#8f99a6", "#7d8794"
LIGHT, BLUE, RED = "#81c4ff", "#16588e", "#e7222e"


def font(size, weight="Medium"):
    return ImageFont.truetype(Path(__file__).parent / "fonts" / f"SairaCondensed-{weight}.ttf", size)


def label(image, text, x, baseline, size, spacing=0, color=GRAY):
    face = font(size)
    draw = ImageDraw.Draw(image)
    for char in text:
        draw.text((round(x), baseline), char, color, font=face, anchor="ls")
        x += face.getlength(char) + spacing


def spread(image, texts, left, right, baseline, size, spacing, red=True):
    face = font(size)
    widths = [face.getlength(text) + spacing * (len(text)-1) for text in texts]
    gap = (right - left - sum(widths)) / (len(texts)-1)
    for text, width in zip(texts, widths):
        color = RED if red and text == texts[-1] else SCALE
        label(image, text, left, baseline, size, spacing, color)
        left += width + gap


def glyphs(width, size):
    face = font(size, "Bold")
    for char in "0123456789− ":
        image = Image.new("RGBA", (width, size))
        ImageDraw.Draw(image).text((width//2, size-4), char, WHITE, font=face, anchor="ms")
        yield image


def captions(text, width):
    for count in range(1, 5):
        image = Image.new("RGBA", (3*width+58, 25))
        label(image, text, (count-1)*width+9, 21, 22, 2)
        yield image


# no panel fill: a filled rectangle shows its edge against iDrive's background
def frame():
    image = Image.new("RGBA", (1024, 374))
    draw = ImageDraw.Draw(image)
    for y in range(16, 356):
        draw.point((730, y), (255, 255, 255, round(255 * (170-abs(186-y)) / 1062)))
    for x, color in zip((18, 56, 94), (LIGHT, BLUE, RED)):
        draw.polygon([(x+2, 6), (x+35, 6), (x+33, 11), (x, 11)], color)
    return image


# the part of the frame that iDrive's split screen leaves
def split_frame():
    return frame().crop((0, 0, 690, 374))


OFF = "#1a1f27"


def track(colors, width, height, tilt, gap, red_zone=None):
    count = len(colors)
    pitch = (width - tilt + gap) / count
    image = Image.new("RGBA", (width*4, height*4))
    draw = ImageDraw.Draw(image)
    segments = []
    for i in range(count):
        x = round(i*pitch*4)
        end = round(((i+1)*pitch-gap)*4)-1
        bottom = height*4-1
        points = [(x+4*tilt, 0), (end+4*tilt, 0), (end, bottom), (x, bottom)]
        segments.append(points)
        draw.polygon(points, "#3a1216" if red_zone is not None and i >= red_zone else OFF)
    yield image.resize((width, height), Image.Resampling.BOX)
    for points, color in zip(segments, colors):
        draw.polygon(points, color)
        yield image.resize((width, height), Image.Resampling.BOX)
