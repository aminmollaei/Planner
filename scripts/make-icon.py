# SPDX-License-Identifier: GPL-3.0-or-later
#
# Draws the Planner logo (spiral notepad with two ticked boxes) at high
# resolution and writes:
#   resources/planner.png  512x512, window and tray icon
#   resources/planner.ico  16-256 px, Windows executable icon
# Needs Pillow:  pip install pillow
#   python scripts/make-icon.py

from pathlib import Path
from PIL import Image, ImageDraw

INK = (31, 33, 43, 255)
PINK = (243, 126, 152, 255)
PAPER = (254, 253, 239, 255)
YELLOW = (254, 246, 170, 255)
WHITE = (255, 255, 255, 255)

S = 2048            # drawing size
PAD = 0.07          # margin around the logo
# The logo is drawn on a 100-unit grid where it spans x 18..82, y 15..84.
K = (1 - 2 * PAD) * S / 69


def px(x, y):
    return ((x - 50) * K + S / 2, (y - 49.5) * K + S / 2)


def line(d, pts, w):
    d.line([px(*p) for p in pts], fill=INK, width=round(w * K), joint="curve")


def draw():
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    lw = round(1.6 * K)
    r = 4 * K

    # Page with pink header.
    d.rounded_rectangle([px(18, 18), px(82, 84)], radius=r, fill=PAPER)
    d.rounded_rectangle([px(18, 18), px(82, 33.4)], radius=r, fill=PINK, corners=(True, True, False, False))
    line(d, [(18, 33.4), (82, 33.4)], 1.4)
    d.rounded_rectangle([px(18, 18), px(82, 84)], radius=r, outline=INK, width=lw)

    # Spiral rings.
    for i in range(8):
        x = 29 + 6 * i
        line(d, [(x, 15), (x, 22.5)], 1.7)

    # Binder holes.
    for cx in (26.5, 73.5):
        d.ellipse([px(cx - 2.2, 24.1), px(cx + 2.2, 28.5)], fill=INK)
        d.ellipse([px(cx - 1.0, 25.3), px(cx + 1.0, 27.3)], fill=WHITE)

    # Two ticked rows.
    for dy in (0, 18):
        d.rectangle([px(29.5, 44.5 + dy), px(39.5, 54.5 + dy)], fill=YELLOW, outline=INK, width=round(1.2 * K))
        line(d, [(32.6, 49.3 + dy), (35, 52 + dy), (40.8, 44 + dy)], 1.4)
        line(d, [(44, 47.5 + dy), (71, 47.5 + dy)], 1.0)
        line(d, [(44, 51.5 + dy), (58.5, 51.5 + dy)], 1.0)
        line(d, [(61, 51.5 + dy), (67, 51.5 + dy)], 1.0)
    return im


def main():
    out = Path(__file__).resolve().parent.parent / "resources"
    out.mkdir(exist_ok=True)
    big = draw()
    big.resize((512, 512), Image.LANCZOS).save(out / "planner.png")
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    big.resize((256, 256), Image.LANCZOS).save(out / "planner.ico", sizes=[(s, s) for s in sizes])
    print("Wrote", out / "planner.png", "and", out / "planner.ico")


if __name__ == "__main__":
    main()
