# This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
# If a copy of the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
# howto.py typed.png reply.png weapon.png out.png: joins three game screenshots into the README picture.
from PIL import Image, ImageDraw, ImageFont
import sys
typed, reply, weapon = (Image.open(p).convert('RGB') for p in sys.argv[1:4])
def font(size):
    f = ImageFont.truetype('C:/Windows/Fonts/bahnschrift.ttf', size); f.set_variation_by_name('Bold Condensed'); return f
W, G, H, O = 1600, 16, 62, '#ff9d00'
CW = (W - 3 * G) // 2; CH = 250
WW = W - 2 * G; WH = round(WW * weapon.height / weapon.width)
im = Image.new('RGB', (W, H + CH + G + H + WH + G), '#14110e'); d = ImageDraw.Draw(im)
def title(x, y, n, text):
    d.ellipse([x, y + 10, x + 42, y + 52], fill=O); d.text((x + 21, y + 31), n, font=font(32), fill='#14110e', anchor='mm')
    d.text((x + 56, y + 31), text, font=font(38), fill='white', anchor='lm')
def chat(src, x, cy):   # same scale for both, so that the text sizes match
    cw = 1000; ch = round(cw * CH / CW); top = min(max(0, cy - ch // 2), src.height - ch)
    im.paste(src.crop((0, top, cw, top + ch)).resize((CW, CH), Image.LANCZOS), (x, H))
s = typed.height / 900
title(G, 0, '1', 'Type a build in chat'); chat(typed, G, round(645 * s))
title(2 * G + CW, 0, '2', 'The mod equips it'); chat(reply, 2 * G + CW, round(545 * s))
y = H + CH + G
title(G, y, '3', 'Weapon, upgrades 2-1-2-2-2 and overclock are set')
im.paste(weapon.resize((WW, WH), Image.LANCZOS), (G, y + H))
# the typed digits next to the rows they set
for n, row in zip('21222', (487, 560, 633, 706, 779)):
    d.text((1556, row - 390 + y + H), n, font=font(46), fill='white', anchor='mm', stroke_width=2, stroke_fill='#14110e')
d.text((1240, 970 - 390 + y + H), 'hoverclock', font=font(40), fill='white', anchor='lm', stroke_width=2, stroke_fill='#14110e')
im.save(sys.argv[4], optimize=True); print(im.size)
