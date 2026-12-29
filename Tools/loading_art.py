"""Pack the supplied loading GIF for Unreal Canvas, Slate and the Windows launcher."""

from pathlib import Path
from PIL import Image, ImageChops, ImageSequence


ROOT = Path(__file__).resolve().parents[1]
ART = (608, 322, 992, 578)
REFLECTION = (688, 456, 912, 504)


def pack():
    with Image.open(ROOT / "ArtSource/Interface/Loading.gif") as gif:
        if gif.size != (1600, 900) or gif.n_frames != 90:
            raise ValueError("Update the loading screen layout for this GIF.")

        background = gif.convert("RGB").getpixel((0, 0))
        atlas = Image.new("RGB", (1120, 1120), background)
        atlas.paste(gif.convert("RGB").crop(ART))
        # Preserve a few pixels around the water for bilinear sampling at any scale.
        for index, frame in enumerate(ImageSequence.Iterator(gif)):
            if frame.info["duration"] != 40:
                raise ValueError(f"Unexpected delay at frame {index}")
            tile = (index % 5 * 224, 256 + index // 5 * 48)
            pixels = frame.convert("RGB")
            atlas.paste(pixels.crop(REFLECTION), tile)

            # Reject a replacement GIF if any moving detail falls outside the strip.
            check = Image.new("RGB", gif.size, background)
            check.paste(atlas.crop((0, 0, 384, 256)), ART)
            x, y = tile
            check.paste(atlas.crop((x, y, x + 224, y + 48)), REFLECTION)
            if ImageChops.difference(check, pixels).getbbox():
                raise ValueError(f"Atlas loses pixels at frame {index}")

        atlas.save(ROOT / "Content/Interface/Canvas/Loading.png")


if __name__ == "__main__":
    pack()
