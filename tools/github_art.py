"""The GitHub page's header, which is also the YouTube thumbnail: the Steam wide capsule (tools/steam_art.py wide())
laid out again at 1280x720 (16:9) from the same pieces - the green grid floor and stars, the GRIDRUNNER COLLECTION
title, each game's ship glowing in its colour over its cover - not the 920x430 picture stretched.

python -I tools/github_art.py [out dir]      (default art\\github\\; needs art\\panels\\ - tools/make_covers.py)

  header_1280x720.png   README header + YouTube thumbnail
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import steam_art as sa  # noqa: E402


def header(w=1280, h=720):
    img = sa.grid_backdrop(w, h, horizon=0.36)
    sa.place_title(img, w // 2, 40, 900)
    cw, ch, gap = 146, 195, 10
    x0 = (w - 8 * cw - 7 * gap) // 2
    y0 = h - ch - 46
    for i, gid in enumerate(sa.ORDER):
        x = x0 + i * (cw + gap)
        sa.framed(img, gid, x, y0, cw, ch)
        s = sa.ship(gid, 122, 86)   # each game's ship over its cover, between the title and the covers
        if s:
            g = sa.glowing(s, sa.ACCENT[gid], 5)
            img.alpha_composite(g, (x + (cw - g.width) // 2, y0 - 34 - s.height - (g.height - s.height) // 2))
    return img.convert('RGB')


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(sa.ROOT, 'art', 'github')
    os.makedirs(out, exist_ok=True)
    header().save(os.path.join(out, 'header_1280x720.png'))
    print('->', out)


if __name__ == '__main__':
    main()
