"""Draw BattleTech Recomp's app icon: "BT" in bold brushed-metal letters on a
dark background. Writes android/res/drawable-nodpi/btech_app_icon.png.

    python tools/make_icon.py [out.png] [size] [font]

The default font is Inter Display Black (SIL Open Font License); pass another
bold font file if it is not installed.
"""
import sys
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
S = 1024  # drawn at this size, then scaled down
FONTS = ['/usr/share/fonts/opentype/inter/InterDisplay-Black.otf',
         'C:/Windows/Fonts/ariblk.ttf', '/System/Library/Fonts/Supplemental/Arial Black.ttf']


def background():
    img = Image.new('RGB', (S, S))
    d = ImageDraw.Draw(img)
    for y in range(S):
        t = y / S
        d.line((0, y, S, y), fill=(int(40 - 22 * t), int(46 - 26 * t), int(56 - 30 * t)))
    return img


def metal(mask):
    """Vertical chrome gradient: bright top, dark horizon, lighter bottom."""
    stops = [(0.00, (250, 252, 255)), (0.40, (176, 186, 200)), (0.50, (70, 80, 96)),
             (0.56, (120, 132, 148)), (1.00, (214, 222, 232))]
    box = mask.getbbox()
    top, bottom = box[1], box[3]
    grad = Image.new('RGB', (S, S))
    d = ImageDraw.Draw(grad)
    for y in range(S):
        t = min(1.0, max(0.0, (y - top) / max(1, bottom - top)))
        for (t0, c0), (t1, c1) in zip(stops, stops[1:]):
            if t <= t1:
                f = (t - t0) / (t1 - t0)
                c = tuple(int(a + (b - a) * f) for a, b in zip(c0, c1))
                break
        d.line((0, y, S, y), fill=c)
    return grad


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'android/res/drawable-nodpi/btech_app_icon.png'
    size = int(sys.argv[2]) if len(sys.argv) > 2 else 512
    font_path = sys.argv[3] if len(sys.argv) > 3 else next(f for f in FONTS if Path(f).is_file())
    font = ImageFont.truetype(font_path, 560)

    # The letters, centred, slightly tightened.
    mask = Image.new('L', (S, S), 0)
    d = ImageDraw.Draw(mask)
    wb = d.textbbox((0, 0), 'B', font=font)
    wt = d.textbbox((0, 0), 'T', font=font)
    gap = -18
    total = (wb[2] - wb[0]) + gap + (wt[2] - wt[0])
    x = (S - total) // 2
    y = (S - (wb[3] - wb[1])) // 2 - wb[1]
    d.text((x - wb[0], y), 'B', font=font, fill=255)
    d.text((x + (wb[2] - wb[0]) + gap - wt[0], y), 'T', font=font, fill=255)

    img = background()
    # Drop shadow, then a dark rim, then the metal face with a bevel highlight.
    shadow = mask.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(18))
    img.paste((0, 0, 0), (0, 22), shadow)
    rim = mask.filter(ImageFilter.MaxFilter(21))
    img.paste((16, 20, 26), (0, 0), rim)
    img.paste(metal(mask), (0, 0), mask)
    edge = ImageChops.subtract(mask, ImageChops.offset(mask, 0, 6)).filter(ImageFilter.GaussianBlur(2))
    img.paste((255, 255, 255), (0, 0), edge.point(lambda v: v * 0.7))
    lower = ImageChops.subtract(mask, ImageChops.offset(mask, 0, -6)).filter(ImageFilter.GaussianBlur(2))
    img.paste((30, 36, 46), (0, 0), lower.point(lambda v: v * 0.6))

    img = img.resize((size, size), Image.LANCZOS)
    out.parent.mkdir(parents=True, exist_ok=True)
    img.save(out, optimize=True)
    print(out)


if __name__ == '__main__':
    main()
