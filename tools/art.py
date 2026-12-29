"""Draws every sprite, the icon, the banner and the banner jingle. Run from the repo root."""
import math, struct, wave, sys
from PIL import Image, ImageDraw, ImageFont
S = 8  # supersampling
CELLS = {5: 44, 6: 37, 7: 32, 8: 28, 9: 25, 10: 22}
COATS = {  # fur, dark marking, muzzle, eyes
    'orange': ('#F59B3C', '#C96A17', '#FFE9CC', '#2E6B3A'),
    'gray': ('#8C96A6', '#5C6678', '#E8ECF2', '#C98A12'),
    'black': ('#3A3644', '#211E29', '#6A6478', '#F2C230'),
    'cream': ('#FFF3DF', '#D9B48A', '#FFFFFF', '#3B7DB8'),
}
INK = '#33241F'

def canvas(w, h=None): return Image.new('RGBA', (w * S, (h or w) * S))
def down(im): return im.resize((im.width // S, im.height // S), Image.LANCZOS)

def cat(size, coat='orange', mood='normal', outline=True):
    im = canvas(size); d = ImageDraw.Draw(im); u = size * S / 100
    fur, dark, muz, eye = COATS[coat]
    P = lambda pts: [(x * u, y * u) for x, y in pts]
    B = lambda x0, y0, x1, y1: (x0 * u, y0 * u, x1 * u, y1 * u)
    big = size > 60
    lw = 4 if big else 6
    def head(g, col):
        d.polygon(P([(8 - g, 50), (11 - g, 4 - g), (24, 5 - g), (52, 28)]), fill=col)
        d.polygon(P([(92 + g, 50), (89 + g, 4 - g), (76, 5 - g), (48, 28)]), fill=col)
        d.ellipse(B(5 - g, 20 - g, 95 + g, 96 + g), fill=col)
    if outline: head(lw, INK)
    head(0, fur)
    d.polygon(P([(16, 34), (18, 14), (35, 27)]), fill='#F7A6A6')
    d.polygon(P([(84, 34), (82, 14), (65, 27)]), fill='#F7A6A6')
    for x, l in ((38, 34), (50, 38), (62, 34)):  # forehead stripes
        d.line(P([(x, 23), (x + (50 - x) * .15, l)]), fill=dark, width=int(5 * u))
    for y in (52, 62):
        d.line(P([(6, y), (17, y + 1)]), fill=dark, width=int(4 * u))
        d.line(P([(94, y), (83, y + 1)]), fill=dark, width=int(4 * u))
    d.ellipse(B(29, 60, 71, 91), fill=muz)
    lines = '#F4EFE8' if coat == 'black' else INK
    ew = 9 if big else 11
    for cx in (30, 70):
        if mood == 'happy':
            d.arc(B(cx - 11, 44, cx + 11, 66), 190, 350, fill=lines, width=int(5 * u))
        elif mood == 'sad':
            d.ellipse(B(cx - ew, 46, cx + ew, 68), fill='white')
            d.ellipse(B(cx - 6, 53, cx + 6, 67), fill=INK)
            s = 1 if cx < 50 else -1
            d.line(P([(cx - 11 * s, 45), (cx + 9 * s, 38)]), fill=lines, width=int(4 * u))
        elif mood == 'angry':
            d.ellipse(B(cx - ew, 45, cx + ew, 67), fill='white')
            d.ellipse(B(cx - 4, 47, cx + 4, 66), fill=INK)
            s = 1 if cx < 50 else -1
            d.polygon(P([(cx - 14 * s, 36), (cx + 14 * s, 50), (cx + 14 * s, 42), (cx - 14 * s, 34)]), fill=lines)
            d.polygon(P([(cx - 14 * s, 34), (cx + 14 * s, 46), (cx + 14 * s, 38), (cx - 14 * s, 30)]), fill=fur)
        else:
            d.ellipse(B(cx - ew, 44, cx + ew, 67), fill='white' if big else eye)
            if big: d.ellipse(B(cx - 7.5, 46, cx + 7.5, 66), fill=eye)
            dy = -4 if mood == 'think' else 0
            d.ellipse(B(cx - 4.5, 49 + dy, cx + 4.5, 65 + dy), fill=INK)
            d.ellipse(B(cx - 4, 49 + dy, cx, 54 + dy), fill='white')
    d.polygon(P([(44, 66), (56, 66), (50, 73)]), fill='#E8707A')
    w = int((3 if big else 5) * u)
    if mood in ('happy', 'angry'):
        d.pieslice(B(40, 66, 60, 90), 0, 180, fill='#8E2F3A')
        if mood == 'angry':
            d.polygon(P([(42, 78), (47, 78), (44.5, 84)]), fill='white'); d.polygon(P([(53, 78), (58, 78), (55.5, 84)]), fill='white')
        else: d.pieslice(B(44, 78, 56, 92), 180, 360, fill='#F08A94')
    elif mood == 'sad': d.arc(B(41, 78, 59, 92), 200, 340, fill=INK, width=w)
    else:
        d.arc(B(37, 68, 50, 82), 10, 170, fill=INK, width=w); d.arc(B(50, 68, 63, 82), 10, 170, fill=INK, width=w)
    if big:
        for s in (-1, 1):
            for y0, y1 in ((72, 67), (77, 78), (82, 89)):
                d.line(P([(50 + s * 24, y0), (50 + s * 47, y1)]), fill=lines, width=int(1.6 * u))
    if mood == 'think': pass
    return down(im)

def glyph(size, fn):
    im = canvas(size); fn(ImageDraw.Draw(im), size * S / 100); return down(im)
def xmark(d, u):
    for a, b in (((20, 20), (80, 80)), ((80, 20), (20, 80))):
        d.line([(a[0] * u, a[1] * u), (b[0] * u, b[1] * u)], fill='white', width=int(17 * u))
        for p in (a, b): d.ellipse([(p[0] - 8.5) * u, (p[1] - 8.5) * u, (p[0] + 8.5) * u, (p[1] + 8.5) * u], fill='white')
def heart(d, u):
    pts = []
    for i in range(200):
        t = i * math.pi / 100
        pts.append(((50 + 2.8 * 16 * math.sin(t) ** 3) * u, (46 - 2.8 * (13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t))) * u))
    d.polygon(pts, fill='white')
def star(d, u):
    d.polygon([((50 + r * math.sin(i * math.pi / 5)) * u, (53 - r * math.cos(i * math.pi / 5)) * u) for i in range(10) for r in [(48 if i % 2 == 0 else 22)]], fill='white')
def paw(d, u):
    d.ellipse([26 * u, 46 * u, 74 * u, 90 * u], fill='white')
    for x, y in ((14, 38), (33, 18), (58, 18), (77, 38)): d.ellipse([(x - 3) * u, y * u - 6 * u, (x + 14) * u, (y + 20) * u], fill='white')
def undo(d, u):
    d.arc([18 * u, 24 * u, 82 * u, 88 * u], 200, 90, fill='white', width=int(13 * u))
    d.polygon([(4 * u, 52 * u), (44 * u, 52 * u), (20 * u, 18 * u)], fill='white')
def bulb(d, u):
    d.ellipse([22 * u, 8 * u, 78 * u, 64 * u], fill='white'); d.polygon([(34 * u, 55 * u), (66 * u, 55 * u), (62 * u, 74 * u), (38 * u, 74 * u)], fill='white')
    d.rounded_rectangle([38 * u, 79 * u, 62 * u, 93 * u], 5 * u, fill='white')
def reset(d, u):
    d.arc([16 * u, 16 * u, 84 * u, 84 * u], 330, 270, fill='white', width=int(13 * u)); d.polygon([(48 * u, 2 * u), (48 * u, 42 * u), (78 * u, 20 * u)], fill='white')
def menu(d, u):
    for y in (18, 43, 68): d.rounded_rectangle([14 * u, y * u, 86 * u, (y + 14) * u], 6 * u, fill='white')

REG = ['#F28B82', '#FBC46D', '#FFF09A', '#A8D672', '#4DB6A4', '#8FD8F2', '#7F9DF0', '#C49AEE', '#F7AFD3', '#C9B49C']
def scene(w, h, cell):
    """A small board used on the icon and banner."""
    im = canvas(w, h); d = ImageDraw.Draw(im)
    rows = ['aab', 'acb', 'ccb']
    n = 3; off = (w - n * cell) / 2 * S; c = cell * S
    for y in range(n):
        for x in range(n): d.rectangle([off + x * c, off + y * c, off + x * c + c, off + y * c + c], fill=REG[{'a': 0, 'b': 5, 'c': 2}[rows[y][x]]], outline=INK, width=S)
    return down(im)

def main():
    names = []
    def out(name, im):  # the clear border stops neighbours in the atlas from bleeding in
        pad = Image.new('RGBA', (im.width + 2, im.height + 2)); pad.paste(im, (1, 1))
        pad.save(f'gfx/{name}.png'); names.append(name)
    def outlined(size, fn, col):
        im = canvas(size); g = glyph(size, fn).resize(im.size, Image.LANCZOS).getchannel('A')
        im.paste(INK, (0, 0), g)
        k = int(size * S * .8); o = (size * S - k) // 2
        im.paste(col, (o, o), g.resize((k, k), Image.LANCZOS)); return down(im)
    for n, c in CELLS.items():
        for coat in COATS: out(f'cat{n}_{coat}', cat(c - 4, coat))
        out(f'x{n}', glyph(round(c * .62), xmark))
    for m in ('normal', 'happy', 'sad', 'angry', 'think'): out(f'big_{m}', cat(112, 'orange', m))
    out('mid_gray', cat(64, 'gray', 'happy')); out('mid_black', cat(64, 'black')); out('mid_cream', cat(64, 'cream', 'happy'))
    out('heart', outlined(30, heart, '#D64545')); out('heart_off', outlined(30, heart, '#F3DFC1'))
    out('star', outlined(36, star, '#FFC83D')); out('star_off', outlined(36, star, '#F3DFC1'))
    f = ImageFont.truetype('gfx/Fredoka-SemiBold.ttf', 46 * S)
    im = canvas(320, 54); d = ImageDraw.Draw(im); d.text((160 * S, 27 * S), 'Whisker Fields', font=f, fill=INK, anchor='mm', stroke_width=5 * S, stroke_fill='white')
    d.text((160 * S, 27 * S), 'Whisker Fields', font=f, fill=INK, anchor='mm'); out('logo', down(im))
    out('star_s', glyph(11, star)); out('paw', glyph(36, paw))
    for nm, f in (('undo', undo), ('bulb', bulb), ('reset', reset), ('menu', menu)): out('i_' + nm, glyph(20, f))
    open('gfx/sprites.t3s', 'w').write('--atlas -f rgba8888 -z auto\n' + ''.join(f'{n}.png\n' for n in names))

    icon = Image.new('RGBA', (48, 48), REG[5]); d = ImageDraw.Draw(icon)
    d.rectangle([0, 0, 23, 47], fill=REG[1]); d.rectangle([24, 26, 47, 47], fill=REG[8]); d.line([24, 0, 24, 47], fill=INK, width=2); d.line([24, 26, 47, 26], fill=INK, width=2)
    icon.alpha_composite(cat(38), (5, 6)); d.rectangle([0, 0, 47, 47], outline=INK); icon.convert('RGB').save('app/icon.png')

    ban = Image.new('RGBA', (256, 128)); d = ImageDraw.Draw(ban)
    d.rounded_rectangle([4, 14, 251, 116], 18, fill='#FFF4E3', outline=INK, width=4)
    f = ImageFont.truetype('gfx/Fredoka-SemiBold.ttf', 38)
    d.text((166, 45), 'Whisker', font=f, fill='#D9702B', anchor='mm'); d.text((166, 83), 'Fields', font=f, fill=INK, anchor='mm')
    ban.alpha_composite(cat(84), (11, 23)); ban.save('app/banner.png')

    rate = 22050; n = int(rate * 1.6); buf = [0.0] * n
    for i, (fr, t0) in enumerate(((523, 0), (659, .14), (784, .28), (1047, .42))):
        for k in range(int(t0 * rate), n):
            t = k / rate - t0; buf[k] += math.exp(-4.5 * t) * (math.sin(2 * math.pi * fr * t) + .3 * math.sin(4 * math.pi * fr * t)) * .2
    with wave.open('app/banner.wav', 'wb') as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(rate)
        w.writeframes(b''.join(struct.pack('<hh', int(v * 30000), int(v * 30000)) for v in buf))
main()
