# This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
# If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
# Draws release/logo.png (1920x1080). Own drawing only: no game or karl.gg artwork.
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import sys
W, H = 1920, 1080
F = 'C:/Windows/Fonts/'
def font(name, size, weight=None):
    f = ImageFont.truetype(F + name, size)
    if weight:
        f.set_variation_by_name(weight)
    return f
im = Image.new('RGB', (W, H), '#14110e')
d = ImageDraw.Draw(im)
for y in range(H):
    t = y / H
    d.line([(0, y), (W, y)], fill=(int(44 - 26 * t), int(31 - 16 * t), int(20 - 8 * t)))
# rock facets
for p, c in [([(1920, 0), (1920, 700), (1500, 420), (1610, 0)], '#33241a'), ([(1610, 0), (1500, 420), (1240, 250), (1330, 0)], '#2a1d15'),
             ([(1920, 700), (1920, 1080), (1390, 1080), (1500, 420)], '#241a13'), ([(0, 1080), (0, 860), (420, 1080)], '#2a1d15')]:
    d.polygon(p, fill=c)
glow = Image.new('RGB', (W, H)); ImageDraw.Draw(glow).ellipse([-300, 520, 1300, 1400], fill='#1d2a10')
im = Image.blend(im, Image.composite(glow, im, glow.convert('L').point(lambda v: 255 if v else 0)).filter(ImageFilter.GaussianBlur(160)), .55)
d = ImageDraw.Draw(im)
O, G, WHT = '#ff9d00', '#62e01a', '#ffffff'
title = font('bahnschrift.ttf', 210, 'Bold Condensed')
d.text((110, 70), 'CHAT', font=title, fill=WHT)
d.text((110 + d.textlength('CHAT ', font=title), 70), 'LOADOUTS', font=title, fill=O)
d.text((118, 318), 'Type a build. Get it equipped.', font=font('bahnschrift.ttf', 74, 'SemiBold Condensed'), fill='#d9cdbf')
# chat panel
x0, y0, x1, y1 = 110, 470, 1810, 985
d.rectangle([x0, y0, x1, y1], fill='#0b0a09'); d.rectangle([x0, y0, x0 + 14, y1], fill=O)
m, mb = font('bahnschrift.ttf', 82, 'SemiBold Condensed'), font('bahnschrift.ttf', 92, 'Bold Condensed')
d.text((180, 505), '/b warthog 21222 light', font=mb, fill=WHT)
d.rectangle([180 + d.textlength('/b warthog 21222 light', font=mb) + 14, 515, 180 + d.textlength('/b warthog 21222 light', font=mb) + 22, 600], fill=O)
d.line([(180, 632), (1750, 632)], fill='#4a3a2a', width=4)
for i, t in enumerate(['== "Warthog" Auto 210 ==', '- Equipped', '- OC: Light-Weight Magazines']):
    d.text((180, 658 + i * 100), t, font=m, fill=G)
im.save(sys.argv[1], optimize=True)
