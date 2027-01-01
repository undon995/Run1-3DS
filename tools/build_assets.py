"""Builds every picture, font and sound the game needs from YOUR copy of Run.swf.
usage: build_assets.py Run.swf      (needs Python with pillow + numpy; takes about a minute)"""
import sys, pathlib, re
sys.path.insert(0, str(pathlib.Path(__file__).parent))
import swfdraw as D
from multiprocessing import Pool
from PIL import Image
ROOT = pathlib.Path(__file__).resolve().parent.parent; OUT = ROOT / 'assets' / 'gfx'
K = 0.6                                             # 400 Flash pixels -> 240 3DS pixels
NEUTRAL = ((256,) * 4, (0,) * 4)
BASE = {'/#1': None, '/_-5u': None, '/#8': None, '/edi': None, '/costumeUnlockNotification': None, '/starfield': None}
m, o = '/_-44', '/options'
hide = lambda p, *n: {f'{p}/{x}': None for x in n}
menu = lambda f: {m: f, **hide(m, 'costumeSelect', '#677', '_-8H'), **hide(m, '_-35', '_-6w', '_-b', '_-G'), **hide(m + '/_-5n', '_-o', '_-6O', '_-2x', 'switch')}
pause = {o: 2, '/starter': 51, **hide(o, '_-5A', '#798', '_-4j', '_-4A'), **hide(o + '/#670', '_-o', '_-6O', '_-2x', 'switch')}
done = {o: 6, '/starter': 51, **hide(o, '#892')}
SCREENS = {'menu': (3, menu(1)), 'select': (3, {**menu(3), m + '/_-3S/_-7D': None}), 'credits': (3, menu(4)),
           'pause_adv': (4, {**pause, **hide(o, 'setDifficulty')}), 'pause_inf': (4, {**pause, **hide(o, '_-3P')}),
           'done_adv': (4, {**done, **hide(o, '_-1O', '_-U')}), 'done_inf': (4, {**done, **hide(o, '_-3D', '_-U')}), 'done_int': (4, {**done, **hide(o, '_-3D', '_-1O')}),
           'unlock': (4, {o: None, '/starter': 51, '/costumeUnlockNotification': 1, '/costumeUnlockNotification/static': None})}
# run, jump, run sideways, jump sideways, other side run, other side jump
CHARS = [('_-1u', '_-1G', '_-75', '_-2k'), ('_-5R', '_-2L', 'null', '_-5Z'), ('_-B', '_-6W', '_-55', 'set', '_-1A', '_-2q'), ('implements', 'try', '_-7t', '_-2E'),
         ('_-26', '_-5c', '_-5E', 'for'), ('_-06', '_-1m', 'catch', '_-5m', '_-1Y', '_-1j'), ('_-5S', '_-3-', '_-08', '_-0j'), ('_-D', '_-5V', '_-8O', '_-5M')]
CS = 27.25 / 50 * K
FONTS = {'level': (712, 30 * K, range(32, 126)), 'start': (719, 50 * K, [ord(c) for c in 'Level 0123456789%']), 'ui': (None, 22 * K, range(32, 126)), 'tiny': (None, 16 * K, range(32, 126)), 'small': (712, 22 * K, range(32, 126)), 'big': (695, 44 * K, range(48, 58))}
S = None
def init(p): global S; S = D.SWF(p); S.byname = {k.strip(): v for k, v in S.sym.items()}
def crop(im):
    b = im.getchannel('A').point(lambda v: 255 if v > 2 else 0).getbbox() or (0, 0, 1, 1)
    b = (b[0], b[1], max(b[2], b[0] + 8), max(b[3], b[1] + 8)); return im.crop(b), b
def job(a):
    kind = a[0]
    if kind == 'screen':
        fr, n = SCREENS[a[1]]; cv = D.canvas(330, 240); S.frames(cv, S.root, (K, 0, 0, K, 0, 0), fr, NEUTRAL, None, {**BASE, **n}, ''); D.finish(cv).save(OUT / f'scr_{a[1]}.png')
    elif kind == 'stars':
        cv = D.canvas(330, 240); cv[..., 3] = 1; S.draw(cv, 640, (K, 0, 0, K, 165, 120)); D.finish(cv).save(OUT / 'stars.png')
    elif kind == 'char':
        c, k = a[1:]; i = S.byname[CHARS[c][k]]; r = []
        for f in range(1, len(S.sprites[i]) + 1):
            cv = D.canvas(96, 96); S.draw(cv, i, (CS, 0, 0, CS, 48, 48), f); im, b = crop(D.finish(cv)); fn = f'c{c}_{k}_{f:02}.png'; im.save(OUT / fn); r.append((fn, b[0] - 48, b[1] - 48))
        return ('char', c, k, r)
    elif kind == 'starter':
        f = a[1]; cv = D.canvas(208, 148); S.frames(cv, S.root, (K, 0, 0, K, -62, -60), 4, NEUTRAL, None, {**BASE, '/starter': f, o: None, '/lText': None, '/levelComplete': None, '/restart': None}, ''); im = D.finish(cv); fn = f'st{f:02}.png'; im.save(OUT / fn); return ('starter', f, im.tobytes())
    elif kind == 'font':
        e = S.edit_info(FONTS[a[1]][0]) if FONTS[a[1]][0] else {'font': 9}; px = FONTS[a[1]][1]; g, codes, adv, div, asc = S.font(e['font']); r = []
        for ch in FONTS[a[1]][2]:
            if ch not in codes: r.append((ch, None, 0, 0, px * .3)); continue
            k = codes.index(ch); cv = D.canvas(80, 64); S.glyph(cv, e['font'], k, 20, 40, px, (255, 255, 255, 255), (1, 0, 0, 1, 0, 0), NEUTRAL, None)
            im, b = crop(D.finish(cv)); fn = f'f_{a[1]}_{ch}.png'; ad = adv[k] * px / 1024 / div
            if ch == 32: r.append((ch, None, 0, 0, ad)); continue
            im.save(OUT / fn); r.append((ch, fn, b[0] - 20, b[1] - 40, ad))
        return ('font', a[1], r)
    elif kind == 'piece':
        n, i, sc, f, w, h, ov = a[1:]; cv = D.canvas(w, h); S.draw(cv, i, (sc, 0, 0, sc, w / 2, h / 2), f, names=ov); D.finish(cv).save(OUT / (n + '.png'))
    elif kind == 'complete':
        cv = D.canvas(330, 240); S.draw(cv, 731, (K, 0, 0, K, 121.75 * K, 171.95 * K)); im = D.finish(cv).crop((60, 92, 270, 128)); im.save(OUT / 'complete.png')
        cv = D.canvas(64, 24); S.draw(cv, 741, (K, 0, 0, K, 64 - (550 - 437.45) * K, 10.5 * K)); D.finish(cv).save(OUT / 'options.png')
if __name__ == '__main__':
    OUT.mkdir(parents=True, exist_ok=True)
    for f in OUT.glob('*.png'): f.unlink()
    J = [('screen', k) for k in SCREENS] + [('stars',), ('complete',)] + [('char', c, k) for c in range(8) for k in range(len(CHARS[c]))] + [('starter', f) for f in range(1, 51)] + [('font', k) for k in FONTS]
    ck = {'/checkMark': None}
    for f in range(1, 12): J += [('piece', f'big{f:02}', 663, .41 * K, f, 28, 28, ck), ('piece', f'small{f:02}', 663, .21 * K, f, 16, 16, ck)]
    J += [('piece', 'check_big', 652, .41 * K, 1, 28, 28, {}), ('piece', 'check_small', 652, .21 * K, 1, 16, 16, {}), ('piece', 'intense', 668, K, 1, 96, 24, {})]
    with Pool(7, init, sys.argv[1:2]) as p: R = [r for r in p.imap_unordered(job, J, 1) if r]
    H = ['/* Generated by tools/build_assets.py */', '#include "gfx.h"']
    chars = sorted(r[1:] for r in R if r[0] == 'char'); files = [q for c in chars for q in c[2]]
    pos = {}; n = 0; fr = [[0] * 6 for _ in range(8)]; st = [[0] * 6 for _ in range(8)]
    for c, k, r in chars: st[c][k] = n; fr[c][k] = len(r); n += len(r)
    H.append(f'const GfxOff gfx_char[{n}] = {{' + ','.join(f'{{{x},{y}}}' for _, x, y in files) + '};')
    H.append('const int gfx_char_first[8][6] = {' + ','.join('{' + ','.join(map(str, q)) + '}' for q in st) + '};')
    H.append('const int gfx_char_frames[8][6] = {' + ','.join('{' + ','.join(map(str, q)) + '}' for q in fr) + '};')
    t3s = lambda n, fs: (ROOT / 'assets' / f'{n}.t3s').write_text('--atlas -f rgba8888 -z lz11\n' + '\n'.join('gfx/' + f for f in fs) + '\n')
    half_at = st[4][0]; H.append(f'const int gfx_char_half = {half_at};')
    t3s('chars0', [f for f, _, _ in files[:half_at]]); t3s('chars1', [f for f, _, _ in files[half_at:]])
    seen = []; use = []; ix = []
    for _, f, b in sorted(r for r in R if r[0] == 'starter'):
        if b not in seen: seen.append(b); use.append(f'st{f:02}.png')
        else: (OUT / f'st{f:02}.png').unlink()
        ix.append(seen.index(b))
    H.append('const unsigned char gfx_starter[51] = {' + ','.join(map(str, ix + [255])) + '};'); half = [use[i:i + 24] for i in range(0, len(use), 24)]
    while len(half) < 3: half.append([use[0]])
    for i, q in enumerate(half[:3]): t3s(f'starter{i}', q)
    ui = ['complete.png', 'options.png', 'intense.png', 'check_big.png', 'check_small.png'] + [f'big{f:02}.png' for f in range(1, 12)] + [f'small{f:02}.png' for f in range(1, 12)]
    for name, r in sorted((r[1], r[2]) for r in R if r[0] == 'font'):
        H.append(f'static const GfxGlyph g_{name}[] = {{' + ','.join(f'{{{ch},{len(ui) + sum(1 for q in r[:i] if q[1])  if fn else -1},{x},{y},{ad:.3f}f}}' for i, (ch, fn, x, y, ad) in enumerate(r)) + '};')
        H.append(f'const GfxFont font_{name} = {{g_{name}, {len(r)}}};'); ui += [q[1] for q in r if q[1]]
    t3s('ui', ui)
    for k in [*SCREENS, 'stars']: (ROOT / 'assets' / f'{k}.t3s').write_text(f'-f {"rgb8" if k == "stars" else "rgba8888"} -z lz11\ngfx/{"" if k == "stars" else "scr_"}{k}.png\n')
    (ROOT / 'source' / 'gfx_data.c').write_text('\n'.join(H) + '\n'); print('characters', n, 'starter images', len(use), 'ui images', len(ui))
