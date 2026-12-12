"""Draw BattleTech Recomp's app icon and box art.

    python tools/make_icon.py [out.png] [size] [font]   # icon, default android/res/drawable-nodpi/btech_app_icon.png
    python tools/make_icon.py --boxart [out.png]        # 512x704 cover, default boxart.png

The default font is Inter Display Black (SIL Open Font License), else Arial Black.
"""
import sys
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
S = 1024  # drawn at this size, then scaled down
FONTS = ['/usr/share/fonts/opentype/inter/InterDisplay-Black.otf',
         'C:/Windows/Fonts/ariblk.ttf', '/System/Library/Fonts/Supplemental/Arial Black.ttf']


def background(w=S, h=S):
    img = Image.new('RGB', (w, h))
    d = ImageDraw.Draw(img)
    for y in range(h):
        t = y / h
        d.line((0, y, w, y), fill=(int(40 - 22 * t), int(46 - 26 * t), int(56 - 30 * t)))
    return img


def metal(mask):
    """Vertical chrome gradient: bright top, dark horizon, lighter bottom."""
    stops = [(0.00, (250, 252, 255)), (0.40, (176, 186, 200)), (0.50, (70, 80, 96)),
             (0.56, (120, 132, 148)), (1.00, (214, 222, 232))]
    box = mask.getbbox()
    top, bottom = box[1], box[3]
    w, h = mask.size
    grad = Image.new('RGB', (w, h))
    d = ImageDraw.Draw(grad)
    for y in range(h):
        t = min(1.0, max(0.0, (y - top) / max(1, bottom - top)))
        for (t0, c0), (t1, c1) in zip(stops, stops[1:]):
            if t <= t1:
                f = (t - t0) / (t1 - t0)
                c = tuple(int(a + (b - a) * f) for a, b in zip(c0, c1))
                break
        d.line((0, y, w, y), fill=c)
    return grad


def emboss(img, mask, rim=21, shadow=22):
    """Paint mask onto img as raised metal: shadow, dark rim, chrome face, bevel."""
    sh = mask.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(18))
    img.paste((0, 0, 0), (0, shadow), sh)
    img.paste((16, 20, 26), (0, 0), mask.filter(ImageFilter.MaxFilter(rim)))
    img.paste(metal(mask), (0, 0), mask)
    edge = ImageChops.subtract(mask, ImageChops.offset(mask, 0, 6)).filter(ImageFilter.GaussianBlur(2))
    img.paste((255, 255, 255), (0, 0), edge.point(lambda v: v * 0.7))
    lower = ImageChops.subtract(mask, ImageChops.offset(mask, 0, -6)).filter(ImageFilter.GaussianBlur(2))
    img.paste((30, 36, 46), (0, 0), lower.point(lambda v: v * 0.6))


def text_mask(size, text, font, cx, cy, tracking=0):
    """A mask with text centred on (cx, cy); tracking adds space between letters."""
    mask = Image.new('L', size, 0)
    d = ImageDraw.Draw(mask)
    boxes = [d.textbbox((0, 0), ch, font=font) for ch in text]
    total = sum(b[2] - b[0] for b in boxes) + tracking * (len(text) - 1)
    x = cx - total // 2
    top = min(b[1] for b in boxes)
    hgt = max(b[3] for b in boxes) - top
    for ch, b in zip(text, boxes):
        d.text((x - b[0], cy - hgt // 2 - top), ch, font=font, fill=255)
        x += b[2] - b[0] + tracking
    return mask


def icon(font_path, size):
    mask = text_mask((S, S), 'BT', ImageFont.truetype(font_path, 560), S // 2, S // 2 - 8, tracking=-18)
    img = background()
    emboss(img, mask)
    return img.resize((size, size), Image.LANCZOS)


def boxart(font_path):
    W, H = 1024, 1408
    img = background(W, H)
    d = ImageDraw.Draw(img)
    # A faint grid, like a map display.
    for x in range(0, W, 64):
        d.line((x, 0, x, H), fill=(44, 52, 64), width=2)
    for y in range(0, H, 64):
        d.line((0, y, W, y), fill=(44, 52, 64), width=2)
    img = Image.blend(img, background(W, H), 0.55)
    d = ImageDraw.Draw(img)
    amber = (255, 168, 38)
    d.rectangle((40, 40, W - 40, H - 40), outline=amber, width=6)
    emboss(img, text_mask((W, H), 'BT', ImageFont.truetype(font_path, 520), W // 2, 560, tracking=-16))
    emboss(img, text_mask((W, H), 'BATTLETECH', ImageFont.truetype(font_path, 118), W // 2, 950, tracking=4),
           rim=11, shadow=10)
    small = ImageFont.truetype(font_path, 54)
    tm = text_mask((W, H), 'RECOMP', small, W // 2, 1080, tracking=22)
    img.paste(amber, (0, 0), tm)
    return img.resize((512, 704), Image.LANCZOS)


def main():
    args = sys.argv[1:]
    font_path = next((f for f in FONTS if Path(f).is_file()), None)
    if args and args[0] == '--boxart':
        if not font_path:
            sys.exit('No default font found (Inter Display Black or Arial Black).')
        out = Path(args[1]) if len(args) > 1 else ROOT / 'boxart.png'
        boxart(font_path).save(out, optimize=True)
        print(out)
        return
    out = Path(args[0]) if args else ROOT / 'android/res/drawable-nodpi/btech_app_icon.png'
    size = int(args[1]) if len(args) > 1 else 512
    if len(args) > 2:
        font_path = args[2]
    if not font_path:
        sys.exit('No default font found; pass a bold font file as the third argument.')
    out.parent.mkdir(parents=True, exist_ok=True)
    icon(font_path, size).save(out, optimize=True)
    print(out)


if __name__ == '__main__':
    main()
