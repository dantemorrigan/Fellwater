"""Build the 1440p loading atlas with Pillow, NumPy and resvg-py."""

from io import BytesIO
from pathlib import Path

import numpy as np
from PIL import Image, ImageSequence
from resvg_py import svg_to_bytes


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "ArtSource/Interface"
FONT = ROOT / "Content/MenuFonts/Alegreya/AlegreyaSC-Medium.ttf"
OUTPUT = ROOT / "Content/Interface/Canvas/Loading.png"
BACKGROUND = (10, 16, 18)
WATER_W, WATER_H = 360, 64
COLUMNS = 5


def reflection(frame):
    """Trace the four moving highlights from the original frame, at subpixel precision."""
    pixels = np.asarray(frame.convert("RGB").crop((688, 461, 913, 498)), dtype=float)
    light = np.maximum(pixels - BACKGROUND, 0)
    result = np.full((WATER_H, WATER_W, 3), BACKGROUND, dtype=float)
    x = (np.arange(WATER_W) + 0.5) / 1.6 - 0.5
    y = np.arange(WATER_H)[:, None]

    for start, end in ((0, 9), (9, 18), (18, 27), (27, 37)):
        band = light[start:end]
        # Integrate the light in each column. The first moment gives the centre
        # line, and the area divided by peak brightness gives the stroke width.
        green = band[:, :, 1]
        green = np.where(green > 4, green, 0)
        area = green.sum(axis=0)
        moment = (np.arange(start, end) + 0.5) @ green
        # Suppress GIF palette noise along the stroke, never across its edges.
        kernel = np.array([1, 2, 3, 2, 1]) / 9
        area = np.convolve(area, kernel, "same")
        moment = np.convolve(moment, kernel, "same")
        peak = band.max(axis=(0, 1))
        center = np.interp(x, np.arange(len(area)), moment / np.maximum(area, 0.01))
        width = np.interp(x, np.arange(len(area)), area / peak[1])

        # Exact pixel coverage between the two contours at the output resolution.
        # The first pixel of this tile sits at output y=738 (source y=461.25).
        top = (center - 0.25 - width / 2) * 1.6
        bottom = (center - 0.25 + width / 2) * 1.6
        coverage = np.clip(np.minimum(bottom, y + 1) - np.maximum(top, y), 0, 1)
        result += coverage[:, :, None] * peak
    return Image.fromarray(result.clip(0, 255).round().astype(np.uint8))


def pack(output=OUTPUT):
    art = svg_to_bytes(svg_path=str(SOURCE / "Loading.svg"), font_files=[str(FONT)],
                       skip_system_fonts=True, zoom=4)
    # Supersample the vector curves before their single resolve to screen pixels.
    still = Image.open(BytesIO(art)).convert("RGB").reduce(4)
    if still.size != (640, 400) or still.crop((38, 304, 602, 360)).getextrema()[1][1] < 200:
        raise ValueError("Check the SVG viewport and the Alegreya SC font.")

    atlas = Image.new("RGB", (COLUMNS * WATER_W, still.height + 18 * WATER_H), BACKGROUND)
    atlas.paste(still)
    with Image.open(SOURCE / "Loading.gif") as gif:
        if gif.size != (1600, 900) or gif.n_frames != 90:
            raise ValueError("Unexpected reflection source.")
        for index, frame in enumerate(ImageSequence.Iterator(gif)):
            if frame.info["duration"] != 40:
                raise ValueError(f"Unexpected delay at frame {index}")
            row, column = divmod(index, COLUMNS)
            atlas.paste(reflection(frame), (column * WATER_W, still.height + row * WATER_H))
    atlas.save(output)


if __name__ == "__main__":
    pack()
