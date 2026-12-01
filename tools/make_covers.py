"""make_covers.py - the launcher's cover panels (art/panels/<id>.png, 900 x 1200 = the panel's 3:4) from the
owner's picked pictures in art/. Never stretched: each source is optionally flattened (quad: the cover's four
corners in a photo, TL TR BR BL, mapped flat to the shape `quad_aspect`) or cropped (box), colour-adjusted
(saturation / brightness / contrast factors), then either cut to 3:4 about a point ('crop') or fitted whole with a
blurred, darkened copy of itself filling the rest ('fit'). Run: python tools/make_covers.py [ids...]"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageEnhance, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
SRC, OUT = ROOT / "art", ROOT / "art" / "panels"
W, H = 900, 1200

COVERS = {
    "gridrunner": dict(src="gridrunner.jpg", mode="fit"),
    "matrix": dict(src="matrix.jpg", mode="fit"),
    # the cassette photo: the inlay's corners from edge lines fitted to it (tilted ~2-3 degrees, some perspective);
    # 0.644 = the inlay's shape (the clean scan voidrunner.png, 206 x 320)
    "voidrunner": dict(src="voidrunner (1).png", quad=[(80.7, 70.7), (604.2, 54.6), (576.2, 956.0), (40.1, 926.0)],
                       quad_aspect=0.644, mode="fit"),
    "sgr": dict(src="super GR.jpg", mode="fit"),
    "grpp": dict(src="gr++ 2.png", mode="crop", centre=(0.5, 0.5), saturation=1.45, brightness=1.3, contrast=1.1),
    # Gridrunner++'s other edition (launcher: the cover while ARSE ON FIRE is chosen)
    "grpp_aof": dict(src="gr++ arse.png", mode="crop", centre=(0.5, 0.5)),
    "grrev": dict(src="GR Rev.jpg", mode="crop", centre=(0.5, 0.35)),
    "grios": dict(src="grios.jpg", mode="crop", centre=(0.5, 0.5)),
}


def crop_to(im, aspect, cx, cy):
    w, h = im.size
    if w / h > aspect:
        nw = round(h * aspect)
        x = min(max(round(cx * w - nw / 2), 0), w - nw)
        return im.crop((x, 0, x + nw, h))
    nh = round(w / aspect)
    y = min(max(round(cy * h - nh / 2), 0), h - nh)
    return im.crop((0, y, w, y + nh))


def flatten(im, quad, aspect):
    """The quad (TL TR BR BL in im) mapped onto an upright rectangle of that aspect, as tall as the quad."""
    h = round(max(quad[3][1] - quad[0][1], quad[2][1] - quad[1][1]))
    w = round(h * aspect)
    dst = [(0, 0), (w, 0), (w, h), (0, h)]
    # PIL's PERSPECTIVE takes the output -> input mapping: solve the 8 coefficients
    a, b = [], []
    for (x, y), (u, v) in zip(dst, quad):
        a.append([x, y, 1, 0, 0, 0, -u * x, -u * y]); b.append(u)
        a.append([0, 0, 0, x, y, 1, -v * x, -v * y]); b.append(v)
    coeffs = np.linalg.solve(np.array(a, float), np.array(b, float))
    return im.transform((w, h), Image.PERSPECTIVE, tuple(coeffs), Image.BICUBIC)


def make(c):
    im = Image.open(SRC / c["src"]).convert("RGB")
    if "quad" in c:
        im = flatten(im, c["quad"], c["quad_aspect"])
    if "box" in c:
        im = im.crop(c["box"])
    for key, enh in (("brightness", ImageEnhance.Brightness), ("contrast", ImageEnhance.Contrast),
                     ("saturation", ImageEnhance.Color)):
        if key in c:
            im = enh(im).enhance(c[key])
    if c["mode"] == "crop":
        return crop_to(im, W / H, *c["centre"]).resize((W, H), Image.LANCZOS)
    back = crop_to(im, W / H, 0.5, 0.5).resize((W // 8, H // 8), Image.LANCZOS)
    back = back.filter(ImageFilter.GaussianBlur(3)).resize((W, H), Image.BICUBIC)
    back = ImageEnhance.Brightness(back).enhance(0.45)
    k = min(W / im.width, H / im.height)
    fg = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
    back.paste(fg, ((W - fg.width) // 2, (H - fg.height) // 2))
    return back


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for cid in sys.argv[1:] or COVERS:
        make(COVERS[cid]).save(OUT / f"{cid}.png", optimize=True)
        print(OUT / f"{cid}.png")


if __name__ == "__main__":
    main()
