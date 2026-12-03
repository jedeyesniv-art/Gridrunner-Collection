"""Steam library art for the Gridrunner Collection shortcut (GridrunnerCollection.exe added to Steam as a non-Steam game,
the launcher's Y button), made from the launcher's covers (art\\panels\\) with their glowing edges in each game's colour,
and the GRIDRUNNER title treatment of Gridrunner iOS's title screen (owner's pick, 2026-12-03).

python -I tools/steam_art.py [out dir]      (default art\\steam\\ - not in git: made from the covers)

  capsule_600x900.png      library grid (portrait; the Deck's main view)
  wide_capsule_920x430.png the "recent games" row
  hero_1920x620.png        the banner at the top of the game's page (no text: Steam puts the logo over it)
  logo.png                 transparent, over the hero
  icon_256.png             the VIC-20 Gridrunner's ship
  preview_title.png        the title alone (to look at)

The title: Gridrunner iOS (Minotaur Project Remastered) draws GRID in cyan and RUNNER in purple, chunky letters on a
9-row grid of tall pixels (1 : 1.346), each with a yellow left edge, a yellow band through the third row and a yellow
base. TITLE below is that grid read back from a 4K capture of its title screen (the owner's, 2026-12-01): each cell's
centre at the measured pitch (9.87 x 13.29 px), snapped to the four colours. COLLECTION's C, O, L and T aren't in it:
made the same way from the title's own letters (C = G without its bar; O = G's top and base, D's sides; L = U's stem,
E's base; T = I's top bar over its stem). R as the title's last R (the first purple R read a blur pixel more).
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
PANELS = os.path.join(ROOT, 'art', 'panels')
SHIPS = os.path.join(ROOT, 'art', 'ships')   # each game's player ship, its own pixels (see art/ships/README.txt)
ORDER = ['gridrunner', 'matrix', 'voidrunner', 'sgr', 'grpp', 'grrev', 'grios', 'gr2018']
ACCENT = {'gridrunner': (90, 255, 120), 'matrix': (170, 120, 255), 'voidrunner': (255, 150, 60),
          'sgr': (255, 220, 70), 'grpp': (255, 90, 170), 'grrev': (80, 200, 255), 'grios': (120, 255, 230),
          'gr2018': (255, 80, 80)}   # (src/launcher_view.cpp kStyles)

# The title's colours, as captured: X = the letter's own colour (cyan GRID, purple RUNNER), Y = its yellow.
CYAN, PURPLE, YELLOW = (58, 171, 185), (136, 14, 201), (208, 186, 34)
RED = (225, 30, 30)   # (the title screen's red text)
PIXEL_ASPECT = 13.29 / 9.87

GLYPHS = {
    'G': ['..YXXXXXXXXXX..', 'YXXXXXXXXXXXXXX', '.YYYYYYYYYYYYYY', 'YXXXX..........', 'YXXXX.YXXXXXXXX',
          'YXXXX..YYYYXXXX', 'YXXXX......XXXX', '.YYXXXXXXXXXXYY', '...YYYYYYYYYY..'],
    'R': ['YXXXXXXXXXXXX..', 'YXXXXXXXXXXXXXX', '.YYYYYYYYYYYYYY', 'YXXXX.....YXXXX', 'YXXXXXXXXXXXXYY',
          'YXXXXYYXXYYYY..', 'YXXXX..YYXX....', 'YXXXX....YYXXXX', '.YYYY......YYYY'],
    'I': ['YXXXXXXXXXXXX', 'YXXXXXXXXXXXX', '.YYYYYYYYYYYY', '....YXXXX....', '....YXXXX....', '....YXXXX....',
          'YXXXXXXXXXXXX', 'YXXXXXXXXXXXX', '.YYYYYYYYYYYY'],
    'D': ['YXXXXXXXXXXXX..', 'YXXXXXXXXXXXXXX', '.YYYYYYYYYYYYYY', 'YXXXX.....YXXXX', 'YXXXX.....YXXXX',
          'YXXXX.....YXXXX', 'YXXXXXXXXXXXXXX', 'YXXXXXXXXXXXXYY', '.YYYYYYYYYYYY..'],
    'U': ['YXXXX.....YXXXX', 'YXXXX.....YXXXX', '.YYYY......YYYY', 'YXXXX.....YXXXX', 'YXXXX.....YXXXX',
          'YXXXX.....YXXXX', 'YXXXXXXXXXXXXXX', '.YYXXXXXXXXXXYY', '...YYYYYYYYYY..'],
    'N': ['YXXXX.....YXXXX', 'YXXXX.....YXXXX', '.YYYY......YYYY', 'YXXXXXX...YXXXX', 'YXXXXXXXX.YXXXX',
          'YXXXXYYXXXXXXXX', 'YXXXX..YYXXXXXX', 'YXXXX....YYXXXX', '.YYYY......YYYY'],
    'E': ['YXXXXXXXXXXXXXX', 'YXXXXXXXXXXXXXX', '.YYYYYYYYYYYYYY', 'YXXXXXXXX......', 'YXXXXXXXX......',
          'YXXXXYYYY......', 'YXXXXXXXXXXXXXX', 'YXXXXXXXXXXXXXX', '.YYYYYYYYYYYYYY'],
    # made in the same construction (not in the title)
    'C': ['..YXXXXXXXXXX..', 'YXXXXXXXXXXXXXX', '.YYYYYYYYYYYYYY', 'YXXXX..........', 'YXXXX..........',
          'YXXXX..........', 'YXXXX..........', '.YYXXXXXXXXXXYY', '...YYYYYYYYYY..'],
    'O': ['..YXXXXXXXXXX..', 'YXXXXXXXXXXXXXX', '.YYYYYYYYYYYYYY', 'YXXXX.....YXXXX', 'YXXXX.....YXXXX',
          'YXXXX.....YXXXX', 'YXXXX.....YXXXX', '.YYXXXXXXXXXXYY', '...YYYYYYYYYY..'],
    'L': ['YXXXX..........', 'YXXXX..........', '.YYYY..........', 'YXXXX..........', 'YXXXX..........',
          'YXXXX..........', 'YXXXXXXXXXXXXXX', 'YXXXXXXXXXXXXXX', '.YYYYYYYYYYYYYY'],
    'T': ['YXXXXXXXXXXXX', 'YXXXXXXXXXXXX', '.YYYYYYYYYYYY', '....YXXXX....', '....YXXXX....', '....YXXXX....',
          '....YXXXX....', '....YXXXX....', '.....YYYY....'],
}
LETTER_GAP, WORD_GAP = 1, 4   # cells (as the title: GRID and RUNNER 4 apart)


def word_cells(parts):
    """[(text, colour), ...] -> a list of 9 rows of (colour or None) cells."""
    rows = [[] for _ in range(9)]
    for n, (text, col) in enumerate(parts):
        if n:
            for r in rows:
                r.extend([None] * WORD_GAP)
        for i, ch in enumerate(text):
            if i:
                for r in rows:
                    r.extend([None] * LETTER_GAP)
            for r, line in zip(rows, GLYPHS[ch]):
                r.extend({'X': col, 'Y': YELLOW, '.': None}[c] for c in line)
    return rows


def render_cells(rows, unit):
    """Cells as crisp blocks: unit px wide, unit x PIXEL_ASPECT tall (RGBA, transparent around)."""
    cols = len(rows[0])
    ys = [round(r * unit * PIXEL_ASPECT) for r in range(len(rows) + 1)]
    xs = [round(c * unit) for c in range(cols + 1)]
    img = Image.new('RGBA', (xs[-1], ys[-1]), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for r, row in enumerate(rows):
        for c, col in enumerate(row):
            if col:
                d.rectangle([xs[c], ys[r], xs[c + 1] - 1, ys[r + 1] - 1], fill=col + (255,))
    return img


def title(width, collection=RED, sub=0.56, gap=0.9):
    """GRIDRUNNER (the iOS title) with COLLECTION under it, sub x its size, `width` px wide; transparent."""
    top = word_cells([('GRID', CYAN), ('RUNNER', PURPLE)])
    bot = word_cells([('COLLECTION', collection)])
    unit = width / len(top[0])
    a = render_cells(top, unit)
    b = render_cells(bot, unit * sub)
    g = round(unit * PIXEL_ASPECT * gap)
    img = Image.new('RGBA', (a.width, a.height + g + b.height), (0, 0, 0, 0))
    img.alpha_composite(a, (0, 0))
    img.alpha_composite(b, ((a.width - b.width) // 2, a.height + g))
    return img


def with_shadow(img, r):
    """A soft black shadow around (legible over any picture)."""
    pad = r * 3
    out = Image.new('RGBA', (img.width + 2 * pad, img.height + 2 * pad), (0, 0, 0, 0))
    a = Image.new('L', out.size, 0)
    a.paste(img.getchannel('A'), (pad, pad))
    a = a.filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(r)).point(lambda v: min(255, int(v * 1.6)))
    sh = Image.new('RGBA', out.size, (0, 0, 0, 0))
    sh.putalpha(a)
    out.alpha_composite(sh)
    out.alpha_composite(img, (pad, pad))
    return out


def place_title(img, cx, y, width, **kw):
    t = with_shadow(title(width, **kw), max(2, width // 120))
    img.alpha_composite(t, (int(cx - t.width / 2), int(y)))
    return int(y) + t.height


def cover(gid, w, h):
    return Image.open(os.path.join(PANELS, gid + '.png')).convert('RGBA').resize((w, h), Image.LANCZOS)


def framed(img, gid, x, y, w, h, edge=None, glow=1.0):
    """A cover with the launcher's glowing edge in its game's colour."""
    col = ACCENT[gid]
    e = edge or max(2, w // 90)
    halo = Image.new('L', (w + 8 * e, h + 8 * e), 0)
    ImageDraw.Draw(halo).rectangle([4 * e, 4 * e, 4 * e + w - 1, 4 * e + h - 1], outline=255, width=e * 2)
    halo = halo.filter(ImageFilter.GaussianBlur(e * 2.2)).point(lambda v: min(255, int(v * 1.8 * glow)))
    layer = Image.new('RGBA', halo.size, col + (0,))
    layer.putalpha(halo)
    img.alpha_composite(layer, (x - 4 * e, y - 4 * e))
    img.alpha_composite(cover(gid, w, h), (x, y))
    ImageDraw.Draw(img).rectangle([x, y, x + w - 1, y + h - 1], outline=tuple(min(255, c // 2 + 128) for c in col) + (255,),
                                  width=max(1, e // 2))


def grid_backdrop(w, h, horizon=0.42, col=(40, 200, 90)):
    """Black with a green perspective grid below the horizon (the title screen's floor) and faint stars above."""
    img = Image.new('RGBA', (w, h), (0, 0, 0, 255))
    lines = Image.new('L', (w, h), 0)
    d = ImageDraw.Draw(lines)
    hy = h * horizon
    vx = w / 2
    for k in range(-24, 25):   # lines to the vanishing point
        x = vx + k * w / 10
        d.line([(vx + (x - vx) * 0.02, hy), (x, h)], fill=110, width=max(1, w // 900))
    for k in range(1, 22):     # cross lines, closer together toward the horizon
        t = (k / 21) ** 2.2
        y = hy + (h - hy) * t
        d.line([(0, y), (w, y)], fill=int(60 + 70 * t), width=max(1, w // 900))
    fade = Image.linear_gradient('L').resize((w, h)).point(lambda v: v)
    lines = Image.composite(lines, Image.new('L', (w, h), 0), fade)
    layer = Image.new('RGBA', (w, h), col + (0,))
    layer.putalpha(lines)
    img.alpha_composite(layer)
    import random
    rnd = random.Random(7)
    st = ImageDraw.Draw(img)
    palette = [(255, 60, 60), (255, 230, 60), (200, 60, 255), (60, 80, 255), (60, 220, 230)]
    for _ in range(int(w * h / 9000)):
        x, y = rnd.randrange(w), rnd.randrange(int(hy))
        s = max(1, w // 700)
        st.rectangle([x, y, x + s, y + s], fill=rnd.choice(palette) + (255,))
    return img


def reflection(img, gid, x, y, w, h, frac=0.3, alpha=0.22):
    from PIL import ImageChops
    c = cover(gid, w, h).transpose(Image.FLIP_TOP_BOTTOM).crop((0, 0, w, int(h * frac)))
    grad = Image.linear_gradient('L').resize((w, int(h * frac))).point(lambda v: int((255 - v) * alpha))
    c.putalpha(ImageChops.multiply(c.getchannel('A'), grad))
    img.alpha_composite(c, (x, y + h + max(2, w // 90)))


def capsule(out):
    w, h = 600, 900
    img = grid_backdrop(w, h, horizon=0.3)
    bottom = place_title(img, w // 2, 34, 540)
    # the eight covers, 3 + 3 + 2, under the title
    cw, ch, gap = 162, 216, 18
    y0 = bottom + 26
    for i, gid in enumerate(ORDER):
        row, col = divmod(i, 3)
        n = 3 if row < 2 else 2
        x0 = (w - n * cw - (n - 1) * gap) // 2
        framed(img, gid, x0 + col * (cw + gap), y0 + row * (ch + gap), cw, ch)
    img.convert('RGB').save(os.path.join(out, 'capsule_600x900.png'))


SHIP_TINT = {'grios': (70, 235, 90)}   # the iOS sprite is white; the game draws it green
SMOOTH_SHIPS = {'grrev'}
# Voidrunner's C64 green and brown read dull beside the others: brighter and more saturated (hue kept) to match the
# Gridrunner ship's pop (owner, 2026-12-03). (saturation, value) each colour is lifted to at least.
SHIP_POP = {'voidrunner': (0.68, 0.88)}


def pop(s, sat, val):
    """Lift each colour of s (in place) to at least this saturation and value, its hue kept."""
    import colorsys
    px = s.load()
    for y in range(s.height):
        for x in range(s.width):
            r, g, b, a = px[x, y]
            h, sv, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
            r, g, b = colorsys.hsv_to_rgb(h, max(sv, sat), max(v, val))
            px[x, y] = (round(r * 255), round(g * 255), round(b * 255), a)
    return s


def ship(gid, box_w, box_h):
    """art/ships/<gid>.png (the game's own sprite) as crisp blocks filling box_w x box_h, or None if missing."""
    p = os.path.join(SHIPS, gid + '.png')
    if not os.path.exists(p):
        return None
    s = Image.open(p).convert('RGBA')
    if gid in SHIP_TINT:
        t = SHIP_TINT[gid]
        s = Image.merge('RGBA', [b.point(lambda v, k=k: v * k // 255) for b, k in zip(s.split()[:3], t)] + [s.getchannel('A')])
    if gid in SHIP_POP:
        pop(s, *SHIP_POP[gid])
    unit = min(box_w / s.width, box_h / s.height)
    if gid in SMOOTH_SHIPS:   # a 3D game's ship (a capture, not pixels): scaled smoothly
        return s.resize((max(1, round(s.width * unit)), max(1, round(s.height * unit))), Image.LANCZOS)
    xs = [round(c * unit) for c in range(s.width + 1)]
    ys = [round(r * unit) for r in range(s.height + 1)]
    img = Image.new('RGBA', (xs[-1], ys[-1]), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for y in range(s.height):
        for x in range(s.width):
            c = s.getpixel((x, y))
            if c[3] > 127:
                d.rectangle([xs[x], ys[y], xs[x + 1] - 1, ys[y + 1] - 1], fill=c[:3] + (255,))
    return img


def glowing(img, col, r):
    """img with a soft glow in col around it."""
    pad = r * 3
    out = Image.new('RGBA', (img.width + 2 * pad, img.height + 2 * pad), col + (0,))
    a = Image.new('L', out.size, 0)
    a.paste(img.getchannel('A'), (pad, pad))
    out.putalpha(a.filter(ImageFilter.GaussianBlur(r)).point(lambda v: int(v * 0.8)))
    out.alpha_composite(img, (pad, pad))
    return out


def wide(out):
    w, h = 920, 430
    img = grid_backdrop(w, h, horizon=0.35)
    bottom = place_title(img, w // 2, 16, 600)
    cw, ch, gap = 100, 133, 11
    x0 = (w - 8 * cw - 7 * gap) // 2
    y0 = max(bottom + 18, h - ch - 30)
    for i, gid in enumerate(ORDER):
        framed(img, gid, x0 + i * (cw + gap), y0, cw, ch)
        # each game's ship over its cover, in the space between the title and the covers
        s = ship(gid, 84, 58)
        if s:
            g = glowing(s, ACCENT[gid], 4)
            img.alpha_composite(g, (x0 + i * (cw + gap) + (cw - g.width) // 2, y0 - 22 - s.height - (g.height - s.height) // 2))
    img.convert('RGB').save(os.path.join(out, 'wide_capsule_920x430.png'))


def hero(out):
    """The launcher's carousel as a banner: eight covers, the middle two largest, reflections; no text."""
    w, h = 1920, 620
    img = grid_backdrop(w, h, horizon=0.38)
    slots = []
    n = len(ORDER)
    for i, gid in enumerate(ORDER):
        d = abs(i - (n - 1) / 2)          # 0.5 .. 3.5
        sc = 1 - (d - 0.5) * 0.1
        ch = int(300 * sc)
        cw = int(ch * 0.75)
        cx = w / 2 + (i - (n - 1) / 2) * 236
        slots.append((d, gid, int(cx - cw / 2), int(230 - ch / 2 + 40), cw, ch))
    for d, gid, x, y, cw, ch in sorted(slots, reverse=True):
        reflection(img, gid, x, y, cw, ch)
        framed(img, gid, x, y, cw, ch, glow=1.0 - (d - 0.5) * 0.15)
        dim = Image.new('RGBA', (cw, ch), (0, 0, 0, int(255 * min(0.5, (d - 0.5) * 0.17))))
        img.alpha_composite(dim, (x, y))
    img.convert('RGB').save(os.path.join(out, 'hero_1920x620.png'))


def logo(out):
    t = with_shadow(title(1280), 10)
    t.save(os.path.join(out, 'logo.png'))
    prev = Image.new('RGBA', (t.width + 80, t.height + 80), (0, 0, 0, 255))
    prev.alpha_composite(t, (40, 40))
    prev.convert('RGB').save(os.path.join(out, 'preview_title.png'))


def vic20_ship(width):
    """The VIC-20 Gridrunner's ship, popped, as crisp blocks about `width` px wide (RGBA). Its pixels as the VIC-20
    shows them: art/ships/gridrunner_vic20.png is retro8's picture (each VIC pixel 2 wide), drawn at vic20lite's PAL
    pixel shape (0.833 wide : 1 tall per picture pixel)."""
    s = pop(Image.open(os.path.join(SHIPS, 'gridrunner_vic20.png')).convert('RGBA'), 0.62, 0.95)   # (owner: pop)
    aspect = 1.593 * 184.0 / 352.0   # (src/native/vic20lite.h kPixelAspect)
    u = width / (s.width * aspect)
    xs = [round(c * u * aspect) for c in range(s.width + 1)]
    ys = [round(r * u) for r in range(s.height + 1)]
    sh = Image.new('RGBA', (xs[-1], ys[-1]), (0, 0, 0, 0))
    d = ImageDraw.Draw(sh)
    for y in range(s.height):
        for x in range(s.width):
            c = s.getpixel((x, y))
            if c[3] > 127:
                d.rectangle([xs[x], ys[y], xs[x + 1] - 1, ys[y + 1] - 1], fill=c[:3] + (255,))
    return sh


def icon_image(size):
    """The icon at `size`: 256 / 128 / 64 the ship glowing over the grid floor; smaller ones the ship alone on black
    (crisp, every pixel readable)."""
    img = Image.new('RGBA', (size, size), (0, 0, 0, 255))
    if size >= 64:
        img.alpha_composite(grid_backdrop(size, size, horizon=0.55))
        sh = vic20_ship(size * 212 / 256)
        g = glowing(sh, (60, 255, 200), max(2, round(size * 7 / 256)))
        img.alpha_composite(g, ((size - g.width) // 2, (size - g.height) // 2 + round(size * 10 / 256)))
    else:
        sh = vic20_ship(size)
        img.alpha_composite(sh, ((size - sh.width) // 2, (size - sh.height) // 2))
    return img


def icon(out):
    """The VIC-20 Gridrunner's ship (owner's pick, 2026-12-03): icon_256.png (Steam's), and res/gridrunner.ico (the
    launcher's program icon, res/gridrunner.rc - in git: the build needs it), 16 to 256 px."""
    icon_image(256).convert('RGB').save(os.path.join(out, 'icon_256.png'))
    sizes = [256, 128, 64, 48, 32, 24, 16]
    ims = [icon_image(n) for n in sizes]
    ims[0].save(os.path.join(ROOT, 'res', 'gridrunner.ico'), format='ICO', sizes=[(n, n) for n in sizes],
                append_images=ims[1:])


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'art', 'steam')
    os.makedirs(out, exist_ok=True)
    missing = [g for g in ORDER if not os.path.exists(os.path.join(PANELS, g + '.png'))]
    if missing:
        sys.exit('no panels for %s (tools/make_covers.py)' % ', '.join(missing))
    for f in (capsule, wide, hero, logo, icon):
        f(out)
        print('made', f.__name__)
    print('->', out)


if __name__ == '__main__':
    main()
