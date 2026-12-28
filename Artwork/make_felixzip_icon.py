"""Generate the original FelixZip application icon.

The mark is an original geometric "F" on a warm orange-to-coral rounded tile.
It is intentionally unrelated to the NanaZip / 7-Zip logo artwork.
"""
from pathlib import Path
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
SIZE = 1024


def lerp(a, b, t):
    return int(round(a + (b - a) * t))


def make_master():
    img = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    # Gradient tile with transparent corners.
    tile_mask = Image.new("L", (SIZE, SIZE), 0)
    ImageDraw.Draw(tile_mask).rounded_rectangle(
        (24, 24, SIZE - 24, SIZE - 24), radius=232, fill=255
    )
    grad = Image.new("RGBA", (SIZE, SIZE))
    px = grad.load()
    c1 = (255, 158, 58)   # warm orange
    c2 = (255, 58, 92)    # coral red
    for y in range(SIZE):
        for x in range(SIZE):
            t = (x + y) / (2 * (SIZE - 1))
            px[x, y] = (lerp(c1[0], c2[0], t), lerp(c1[1], c2[1], t),
                        lerp(c1[2], c2[2], t), 255)
    img.paste(grad, (0, 0), tile_mask)

    d = ImageDraw.Draw(img)
    # Subtle inner highlight rim.
    d.rounded_rectangle(
        (50, 50, SIZE - 50, SIZE - 50), radius=212,
        outline=(255, 255, 255, 64), width=10
    )

    # Original geometric F monogram, drawn with thick rounded strokes.
    white = (255, 255, 255, 255)
    d.rounded_rectangle((292, 232, 410, 792), radius=58, fill=white)
    d.rounded_rectangle((292, 232, 742, 348), radius=58, fill=white)
    d.rounded_rectangle((292, 478, 648, 590), radius=56, fill=white)
    return img


def main():
    HERE.mkdir(parents=True, exist_ok=True)
    master = make_master()
    master.resize((512, 512), Image.LANCZOS).save(HERE / "FelixZip-icon-512.png")
    png256 = master.resize((256, 256), Image.LANCZOS)
    png256.save(HERE / "FelixZip-icon-256.png")
    ico = master.resize((256, 256), Image.LANCZOS)
    ico.save(
        HERE / "FelixZip.ico",
        format="ICO",
        sizes=[(256, 256), (128, 128), (64, 64), (48, 48), (32, 32), (24, 24), (16, 16)],
    )
    print("generated", HERE)


if __name__ == "__main__":
    main()