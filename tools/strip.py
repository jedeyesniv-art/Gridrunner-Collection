# strip.py <out.png> <y0> <y1> <scale> <img...> - the rows y0..y1 of each picture, stacked and scaled (nearest): for
# comparing in-between frames of the enhanced renderer (retro8 --glide).
import sys
from PIL import Image

out, y0, y1, scale = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
ims = [Image.open(p).convert('RGB') for p in sys.argv[5:]]
w = max(i.width for i in ims)
h = y1 - y0
sheet = Image.new('RGB', (w, (h + 1) * len(ims)), (60, 60, 60))
for k, im in enumerate(ims):
    sheet.paste(im.crop((0, y0, im.width, y1)), (0, k * (h + 1)))
sheet.resize((sheet.width * scale, sheet.height * scale), Image.NEAREST).save(out)
