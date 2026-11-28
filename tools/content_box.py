# content_box.py <name> <img...> - the box (x0 y0 x1 y1, exclusive) of everything drawn over a set of pictures: pixels
# that differ from the picture's commonest colour (its background), unioned over all of them. For working out how
# much of a version's picture is dead space (the zoom crop, games8 Version::fill_box).
import sys
from PIL import Image, ImageChops

name, paths = sys.argv[1], sys.argv[2:]
box, size = None, None
for p in paths:
    im = Image.open(p).convert('RGB')
    size = im.size
    bg = max(im.getcolors(1 << 20), key=lambda c: c[0])[1]
    b = ImageChops.difference(im, Image.new('RGB', im.size, bg)).getbbox()
    if b is None:
        continue
    box = b if box is None else (min(box[0], b[0]), min(box[1], b[1]), max(box[2], b[2]), max(box[3], b[3]))
print(name, size, box, 'content %dx%d' % (box[2] - box[0], box[3] - box[1]) if box else '')
