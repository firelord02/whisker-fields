"""Draws every sprite, the icon, the banner and the banner jingle. Run from the repo root."""
import math, struct, wave
from PIL import Image, ImageDraw, ImageFont
S = 8  # supersampling
CELLS = {5: 44, 6: 37, 7: 32, 8: 28, 9: 25, 10: 22}
COATS = {  # fur, marking, belly
    'orange': ('#F9BE82', '#E8935A', '#FFF1DE'),
    'gray': ('#B9C3D4', '#8794AD', '#EEF2F8'),
    'black': ('#A98A78', '#80604F', '#E9D8CB'),
    'cream': ('#FFF8EC', '#F3B98A', '#FFFFFF'),
}
INK = '#5E3423'; PINK = '#F7A9B4'; MINT = '#BFE3DB'

def canvas(w, h=None): return Image.new('RGBA', (w * S, (h or w) * S))
def down(im): return im.resize((im.width // S, im.height // S), Image.LANCZOS)

def spline(pts, closed=True, steps=14):
    n = len(pts); out = []
    at = (lambda i: pts[i % n]) if closed else (lambda i: pts[max(0, min(n - 1, i))])
    for i in range(n if closed else n - 1):
        p0, p1, p2, p3 = at(i - 1), at(i), at(i + 1), at(i + 2)
        for s in range(steps):
            t = s / steps
            out.append(tuple(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3) for a, b, c, d in zip(p0, p1, p2, p3)))
    return out if closed else out + [pts[-1]]

def cat(size, coat='orange', mood='normal'):
    """A round loaf of a cat: egg body, dot eyes, rosy cheeks, pale belly and a curled tail."""
    im = canvas(size); d = ImageDraw.Draw(im); u = size * S / 100
    fur, dark, belly = COATS[coat]
    big = size > 48
    lw = 4.6 if big else 7
    P = lambda pts: [(x * u, y * u) for x, y in pts]
    def stroke(pts, col=INK, w=lw):
        pts = P(pts); r = w * u / 2
        d.line(pts, fill=col, width=int(w * u))
        for x, y in pts: d.ellipse([x - r, y - r, x + r, y + r], fill=col)
    def dot(x, y, rx, ry=None, col=INK): ry = ry or rx; d.ellipse([(x - rx) * u, (y - ry) * u, (x + rx) * u, (y + ry) * u], fill=col)
    # tail, behind the body
    tail = spline([(72, 89), (84, 86), (89, 74), (83, 65)], False)
    stroke(tail, INK, 10 + 2 * lw); stroke(tail, fur, 10); stroke(tail[-10:], dark, 10)
    half = [(45, 20), (37, 17), (27, 6), (20, 10), (16, 27), (9, 48), (6, 70), (13, 88), (30, 95)]
    body = spline(half + [(45, 96)] + [(90 - x, y) for x, y in reversed(half[1:])])
    d.polygon(P(body), fill=fur)
    mask = Image.new('L', im.size); ImageDraw.Draw(mask).polygon(P(body), fill=255)
    mk = Image.new('RGBA', im.size); m = ImageDraw.Draw(mk)
    E = lambda x, y, rx, ry, c: m.ellipse([(x - rx) * u, (y - ry) * u, (x + rx) * u, (y + ry) * u], fill=c)
    E(45, 84, 21, 19, belly)
    if coat == 'cream': E(20, 14, 17, 19, dark); E(84, 62, 14, 13, '#C9A592')  # calico patches
    else:
        E(45, 16, 8, 12, dark)                                      # one soft blaze
        E(5, 66, 9, 6, dark); E(6, 80, 9, 5, dark)
    im.paste(mk, (0, 0), Image.composite(mk.getchannel('A'), Image.new('L', im.size), mask))
    d = ImageDraw.Draw(im)
    stroke(body + body[:2])
    for x in (35, 55):  # front paws
        stroke(spline([(x - 5, 88), (x - 4, 95), (x + 4, 95), (x + 5, 88)], False), INK, lw * .8)
    if big:
        for s in (-1, 1):
            for y0, y1 in ((43, 40), (50, 51)): stroke([(45 + s * 31, y0), (45 + s * 44, y1)], INK, 2.4)
    dot(22, 49, 5.5, 3.8, PINK); dot(68, 49, 5.5, 3.8, PINK)
    ey, er = 41, 4.3 if big else 5.6
    if mood == 'happy':
        for x in (28, 62): stroke(spline([(x - 6, ey + 2), (x, ey - 4), (x + 6, ey + 2)], False), INK, 3.6)
    else:
        for x in (28, 62):
            dot(x, ey, er)
            if big: dot(x - 1.4 + (1 if mood == 'think' else 0), ey - 1.8, 1.4, None, 'white')
    if mood == 'sad':
        stroke([(22, 34), (31, 30)], INK, 2.8); stroke([(68, 34), (59, 30)], INK, 2.8); dot(67, 55, 3, 4.5, '#8CCBEE')
    if mood == 'angry': stroke([(21, 30), (33, 35)], INK, 3.4); stroke([(69, 30), (57, 35)], INK, 3.4)
    if mood == 'think': stroke([(57, 31), (67, 29)], INK, 2.8)
    w = 2.8 if big else 4.6
    if mood in ('happy', 'angry'):
        d.pieslice([38 * u, 39 * u, 52 * u, 57 * u], 0, 180, fill='#C9525F')
        d.arc([38 * u, 39 * u, 52 * u, 57 * u], 0, 180, fill=INK, width=int(2.6 * u)); stroke([(38, 48), (52, 48)], INK, 2.6)
        if mood == 'angry': d.polygon(P([(41, 49), (45, 49), (43, 53)]), fill='white'); d.polygon(P([(45, 49), (49, 49), (47, 53)]), fill='white')
    elif mood == 'sad': stroke(spline([(40, 51), (45, 47.5), (50, 51)], False), INK, w)
    else: stroke(spline([(37, 46), (41, 49.5), (45, 46), (49, 49.5), (53, 46)], False), INK, w)
    if big:  # collar with a bell
        stroke(spline([(13, 60), (30, 65.5), (45, 67), (60, 65.5), (77, 60)], False), INK, 7.4)
        stroke(spline([(14, 60), (30, 65.5), (45, 67), (60, 65.5), (76, 60)], False), '#EE8093', 3.8)
        dot(45, 71, 6.2); dot(45, 71, 4.2, None, '#FFD75E'); dot(45, 72.5, 1.2)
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
    d.polygon([((50 + r * math.sin(i * math.pi / 5)) * u, (53 - r * math.cos(i * math.pi / 5)) * u) for i in range(10) for r in [(48 if i % 2 == 0 else 24)]], fill='white')
def dotg(d, u): d.ellipse([4 * u, 4 * u, 96 * u, 96 * u], fill='white')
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

def poly(d, u, pts): d.polygon([(x * u, y * u) for x, y in pts], fill='white')
def bar(d, u, x0, y0, x1, y1): d.rounded_rectangle([x0 * u, y0 * u, x1 * u, y1 * u], 5 * u, fill='white')
def play(d, u): poly(d, u, [(22, 10), (22, 90), (90, 50)])
def pause(d, u): bar(d, u, 18, 12, 42, 88); bar(d, u, 58, 12, 82, 88)
def nxt(d, u): poly(d, u, [(10, 14), (10, 86), (68, 50)]); bar(d, u, 70, 14, 88, 86)
def prev(d, u): poly(d, u, [(90, 14), (90, 86), (32, 50)]); bar(d, u, 12, 14, 30, 86)
def order(d, u):
    for y in (18, 43, 68): bar(d, u, 6, y, 54, y + 14)
    bar(d, u, 71, 14, 83, 70); poly(d, u, [(58, 62), (96, 62), (77, 92)])
def shuffle(d, u):
    for a, b in ((26, 74), (74, 26)):
        d.line([(6 * u, a * u), (26 * u, a * u), (56 * u, b * u), (74 * u, b * u)], fill='white', width=int(12 * u), joint='curve')
        poly(d, u, [(70, b - 20), (70, b + 20), (97, b)])
def repeat(d, u):
    d.arc([14 * u, 14 * u, 86 * u, 86 * u], 300, 240, fill='white', width=int(12 * u)); poly(d, u, [(46, 0), (46, 40), (78, 20)])
    bar(d, u, 44, 48, 56, 72)
def speaker(d, u):
    bar(d, u, 6, 34, 30, 66); poly(d, u, [(22, 40), (54, 12), (54, 88), (22, 60)])
    for r in (16, 34): d.arc([(54 - r) * u, (50 - r) * u, (54 + r) * u, (50 + r) * u], 315, 45, fill='white', width=int(10 * u))
def back(d, u): poly(d, u, [(6, 50), (50, 12), (50, 88)]); bar(d, u, 44, 38, 92, 62)
def helpq(d, u):
    d.arc([24 * u, 8 * u, 76 * u, 58 * u], 180, 80, fill='white', width=int(14 * u)); bar(d, u, 43, 46, 57, 70); d.ellipse([41 * u, 78 * u, 59 * u, 96 * u], fill='white')
def gear(d, u):
    for i in range(8):
        a = i * math.pi / 4; c, s = math.cos(a), math.sin(a)
        poly(d, u, [(50 + r * c - o * s, 50 + r * s + o * c) for r, o in ((28, -11), (46, -8), (46, 8), (28, 11))])
    d.ellipse([18 * u, 18 * u, 82 * u, 82 * u], fill='white'); d.ellipse([36 * u, 36 * u, 64 * u, 64 * u], fill=(0, 0, 0, 0))
def note(d, u):
    d.ellipse([8 * u, 62 * u, 42 * u, 90 * u], fill='white'); d.ellipse([56 * u, 54 * u, 90 * u, 82 * u], fill='white')
    bar(d, u, 32, 16, 42, 78); bar(d, u, 80, 8, 90, 70); poly(d, u, [(32, 16), (90, 6), (90, 26), (32, 36)])

def jukebox(w, h, small=False):
    """A round-topped jukebox with cat ears, a record behind the glass and a speaker grille."""
    im = canvas(w, h); d = ImageDraw.Draw(im); u = w * S / 100; H = h * S / u; lw = 7 if small else 3.4
    def shell(m, top, col):  # arch on top of a box, m in from the edge
        r = 50 - m
        d.pieslice([m * u, top * u, (100 - m) * u, (top + 2 * r) * u], 180, 360, fill=col); d.rectangle([m * u, (top + r) * u, (100 - m) * u, (H - m + 2) * u], fill=col)
    for s in (-1, 1):
        ear = [(50 + s * 41, 40), (50 + s * 42, 3), (50 + s * 12, 18)]
        P = [(x * u, y * u) for x, y in ear]
        d.polygon(P, fill='#EE8093'); d.line(P + P[:2], fill=INK, width=int(lw * u), joint='curve')
    top = 10
    shell(4, top, INK); shell(4 + lw, top + lw, '#EE8093')
    shell(13, top + 9, INK if small else '#FFD75E'); shell(19 if not small else 15, top + (15 if not small else 11), '#FFF1DE')
    cy = top + 47
    d.ellipse([24 * u, (cy - 26) * u, 76 * u, (cy + 26) * u], fill=INK)
    if not small:
        for r in (22, 18): d.ellipse([(50 - r) * u, (cy - r) * u, (50 + r) * u, (cy + r) * u], outline='#86604E', width=int(1.2 * u))
    d.ellipse([(50 - 11) * u, (cy - 11) * u, 61 * u, (cy + 11) * u], fill='#F9B4C0'); d.ellipse([47 * u, (cy - 3) * u, 53 * u, (cy + 3) * u], fill=INK)
    y = cy + 31
    d.rectangle([4 * u, y * u, 96 * u, (H - 3) * u], fill=INK); d.rectangle([(4 + lw) * u, (y + lw) * u, (96 - lw) * u, (H - 3 - lw) * u], fill='#CFC0F5')
    if not small:
        for i in range(5): d.rounded_rectangle([(20 + i * 13) * u, (y + 10) * u, (28 + i * 13) * u, (H - 13) * u], 4 * u, fill=INK)
    return down(im)

def dots(d, w, h, step, r, u=1):
    for j in range(-1, h // step + 2):
        for i in range(-1, w // step + 2):
            x, y = i * step + (step // 2 if j % 2 else 0), j * step
            d.ellipse([(x - r) * u, (y - r) * u, (x + r) * u, (y + r) * u], fill='white')

def main():
    names = []
    def out(name, im):  # the clear border stops neighbours in the atlas from bleeding in
        pad = Image.new('RGBA', (im.width + 2, im.height + 2)); pad.paste(im, (1, 1))
        pad.save(f'gfx/{name}.png'); names.append(name)
    def outlined(size, fn, col):
        im = canvas(size); g = glyph(size, fn).resize(im.size, Image.LANCZOS).getchannel('A')
        im.paste(INK, (0, 0), g)
        k = int(size * S * .76); o = (size * S - k) // 2
        im.paste(col, (o, o), g.resize((k, k), Image.LANCZOS)); return down(im)
    for n, c in CELLS.items():
        for coat in COATS: out(f'cat{n}_{coat}', cat(c - 3, coat))
        out(f'x{n}', glyph(round(c * .62), xmark))
    for m in ('normal', 'happy', 'sad', 'angry', 'think'): out(f'big_{m}', cat(124, 'orange', m))
    out('mid_gray', cat(76, 'gray', 'happy')); out('mid_black', cat(76, 'black')); out('mid_cream', cat(76, 'cream', 'happy')); out('mid_sad', cat(60, 'gray', 'sad'))
    out('heart', outlined(30, heart, '#F2798A')); out('heart_off', outlined(30, heart, '#FFF8EC'))
    out('star', outlined(36, star, '#FFD75E')); out('star_off', outlined(36, star, '#FFF8EC'))
    f = ImageFont.truetype('gfx/Fredoka-SemiBold.ttf', 46 * S)
    im = canvas(330, 58); d = ImageDraw.Draw(im); d.text((165 * S, 29 * S), 'Whisker Fields', font=f, fill=INK, anchor='mm', stroke_width=5 * S, stroke_fill='white')
    d.text((165 * S, 29 * S), 'Whisker Fields', font=f, fill=INK, anchor='mm'); out('logo', down(im))
    out('star_s', glyph(11, star)); out('dot', glyph(13, dotg))
    for nm, f in (('undo', undo), ('bulb', bulb), ('reset', reset), ('menu', menu), ('play', play), ('pause', pause), ('next', nxt), ('prev', prev), ('order', order), ('shuffle', shuffle),
                  ('repeat', repeat), ('volume', speaker), ('back', back), ('help', helpq), ('gear', gear), ('note', note)): out('i_' + nm, glyph(20, f))
    out('juke', jukebox(116, 158)); out('juke_s', jukebox(24, 28, True))
    open('gfx/sprites.t3s', 'w').write('--atlas -f rgba8888 -z auto\n' + ''.join(f'{n}.png\n' for n in names))

    im = canvas(48); d = ImageDraw.Draw(im); d.rectangle([0, 0, 48 * S, 48 * S], fill=MINT); dots(d, 48, 48, 16, 1.8, S)
    icon = down(im); icon.alpha_composite(cat(44), (4, 2)); ImageDraw.Draw(icon).rectangle([0, 0, 47, 47], outline=INK); icon.convert('RGB').save('app/icon.png')

    im = canvas(256, 128); d = ImageDraw.Draw(im); d.rectangle([0, 0, 256 * S, 128 * S], fill=MINT); dots(d, 256, 128, 26, 3, S)
    mask = Image.new('L', im.size); ImageDraw.Draw(mask).rounded_rectangle([4 * S, 12 * S, 252 * S, 118 * S], 20 * S, fill=255)
    ban = canvas(256, 128); ban.paste(im, (0, 0), mask); d = ImageDraw.Draw(ban)
    d.rounded_rectangle([4 * S, 12 * S, 252 * S, 118 * S], 20 * S, outline=INK, width=4 * S)
    f = ImageFont.truetype('gfx/Fredoka-SemiBold.ttf', 37 * S)
    for t, y in (('Whisker', 46), ('Fields', 84)): d.text((170 * S, y * S), t, font=f, fill=INK, anchor='mm', stroke_width=4 * S, stroke_fill='white'); d.text((170 * S, y * S), t, font=f, fill=INK, anchor='mm')
    ban = down(ban); ban.alpha_composite(cat(90), (12, 20)); ban.save('app/banner.png')

    rate = 22050; n = int(rate * 1.6); buf = [0.0] * n
    for i, (fr, t0) in enumerate(((523, 0), (659, .14), (784, .28), (1047, .42))):
        for k in range(int(t0 * rate), n):
            t = k / rate - t0; buf[k] += math.exp(-4.5 * t) * (math.sin(2 * math.pi * fr * t) + .3 * math.sin(4 * math.pi * fr * t)) * .2
    with wave.open('app/banner.wav', 'wb') as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(rate)
        w.writeframes(b''.join(struct.pack('<hh', int(v * 30000), int(v * 30000)) for v in buf))
main()
