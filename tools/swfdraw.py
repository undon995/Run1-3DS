"""Minimal SWF software renderer (shapes, sprites, buttons, static/edit text) using PIL + numpy.
render(id, frame, matrix, size) -> RGBA premultiplied-correct image."""
import struct, sys, zlib, math
import numpy as np
from PIL import Image, ImageDraw, ImageChops
import importlib.util, pathlib
_argv = sys.argv
spec = importlib.util.spec_from_file_location('swfmap', pathlib.Path(__file__).with_name('swfmap.py'))
M = importlib.util.module_from_spec(spec)
SS = 4


class SWF:
    def __init__(s, path):
        sys.argv = ['x', path]; spec.loader.exec_module(M); sys.argv = _argv
        s.d = M.d; s.tag = {}; s.code = {}; s.sym = {}; s.cache = {}
        for c, t in M.tags(s.d, M.start):
            if c in M.names and len(t) >= 2:
                i = struct.unpack_from('<H', t)[0]; s.tag[i] = t; s.code[i] = c
            if c == 76:
                p = 2
                for _ in range(struct.unpack_from('<H', t)[0]):
                    i = struct.unpack_from('<H', t, p)[0]; e = t.index(0, p + 2); s.sym[t[p + 2:e].decode()] = i; p = e + 1
        s.sprites = {i: M.timeline(s.tag[i], 4) for i, c in s.code.items() if c == 39}
        s.root = M.timeline(s.d, M.start)
        s.text_override = {}

    # ---------- shape parsing
    def styles(s, b, t, v, morph=False):
        def col():
            p = b.o; n = 4 if v >= 3 else 3; r = tuple(t[p:p + n]); b.p += n * 8
            return r if n == 4 else r + (255,)
        def cnt():
            p = b.o; n = t[p]; b.p += 8
            if n == 255: n = struct.unpack_from('<H', t, p + 1)[0]; b.p += 16
            return n
        def fill():
            p = b.o; k = t[p]; b.p += 8
            if k == 0: return ('s', col())
            if k in (0x10, 0x12, 0x13):
                m = M.matrix(b); q = t[b.o]; b.p += 8; g = []
                for _ in range(q & 15):
                    r = t[b.o]; b.p += 8; g.append((r, col()))
                if k == 0x13: b.p += 16
                return ('l' if k == 0x10 else 'r', m, g)
            i = struct.unpack_from('<H', t, b.o)[0]; b.p += 16; m = M.matrix(b)
            return ('b', i, m)
        fs = [fill() for _ in range(cnt())]; ls = []
        for _ in range(cnt()):
            w = struct.unpack_from('<H', t, b.o)[0] / 20; b.p += 16
            if v < 4: ls.append((w, col()))
            else:
                b.u(2); j = b.u(2); hf = b.u(1); b.u(3); b.u(5); b.u(1); b.u(2)
                if j == 2: b.p += 16
                ls.append((w, fill()[1] if hf else col()))
        n = b.u(4); k = b.u(4)
        return fs, ls, n, k

    def records(s, b, t, v, fs, ls, nf, nl):
        """returns layers: list of (fills, lines, {fill: [edges]}, {line: [edges]})"""
        layers = []; F = {}; L = {}; x = y = 0; f0 = f1 = l = 0
        while True:
            if b.u(1) == 0:
                fl = b.u(5)
                if fl == 0: break
                if fl & 1: n = b.u(5); x = b.s(n); y = b.s(n)
                if fl & 2: f0 = b.u(nf)
                if fl & 4: f1 = b.u(nf)
                if fl & 8: l = b.u(nl)
                if fl & 16:
                    layers.append((fs, ls, F, L)); F = {}; L = {}
                    fs, ls, nf, nl = s.styles(b, t, v)
            else:
                st = b.u(1); n = b.u(4) + 2; x0, y0 = x, y
                if st:
                    if b.u(1): x += b.s(n); y += b.s(n)
                    elif b.u(1): y += b.s(n)
                    else: x += b.s(n)
                    pts = [(x0, y0), (x, y)]
                else:
                    cx = x + b.s(n); cy = y + b.s(n); x = cx + b.s(n); y = cy + b.s(n)
                    pts = [((1 - u) ** 2 * x0 + 2 * u * (1 - u) * cx + u * u * x, (1 - u) ** 2 * y0 + 2 * u * (1 - u) * cy + u * u * y) for u in (i / 8 for i in range(9))]
                if f0: F.setdefault(f0, []).append(pts[::-1])
                if f1: F.setdefault(f1, []).append(pts)
                if l: L.setdefault(l, []).append(pts)
        layers.append((fs, ls, F, L))
        return layers

    def shape(s, i):
        if i not in s.cache:
            t = s.tag[i]; v = {2: 1, 22: 2, 32: 3, 83: 4}[s.code[i]]
            b = M.B(t, 2); M.rect(b)
            if v == 4: M.rect(b); b.p += 8
            s.cache[i] = s.records(b, t, v, *s.styles(b, t, v))
        return s.cache[i]

    def morph(s, i, ratio):
        """DefineMorphShape with interpolated fills (the outlines in Run.swf do not change)."""
        t = s.tag[i]; r = ratio / 65535; b = M.B(t, 2); M.rect(b); M.rect(b); b.p += 32; mix = lambda x, y: tuple(u + (v - u) * r for u, v in zip(x, y))
        def take(n): p = b.o; b.p += n * 8; return tuple(t[p:p + n])
        fs = []; ls = []
        for _ in range(take(1)[0]):
            k = take(1)[0]
            if k == 0: a = take(4); fs.append(('s', mix(a, take(4))))
            else:
                m0 = M.matrix(b); m1 = M.matrix(b); g = []
                for _ in range(take(1)[0] & 15): r0 = take(1); c0 = take(4); r1 = take(1); g.append((mix(r0, r1)[0], mix(c0, take(4))))
                fs.append(('l' if k == 0x10 else 'r', mix(m0, m1), g))
        for _ in range(take(1)[0]): w = take(4); a = take(4); ls.append((struct.unpack('<H', bytes(w[:2]))[0] / 20, mix(a, take(4))))
        nf = b.u(4); nl = b.u(4); return s.records(b, t, 3, fs, ls, nf, nl)

    @staticmethod
    def loops(edges):
        from collections import defaultdict
        st = defaultdict(list)
        for k, e in enumerate(edges): st[e[0]].append(k)
        used = set(); out = []
        for k in range(len(edges)):
            if k in used: continue
            used.add(k); path = list(edges[k])
            while path[-1] != path[0]:
                c = [j for j in st[path[-1]] if j not in used]
                if not c: break
                used.add(c[0]); path += edges[c[0]][1:]
            out.append(path)
        return out

    # ---------- drawing (canvas = float premultiplied RGBA at SS scale)
    @staticmethod
    def box(pts, pad, w, h):
        xs = [p[0] for q in pts for p in q]; ys = [p[1] for q in pts for p in q]
        x0, y0 = max(0, int(min(xs) - pad)), max(0, int(min(ys) - pad)); x1, y1 = min(w, int(max(xs) + pad) + 2), min(h, int(max(ys) + pad) + 2)
        return (x0, y0, x1, y1) if x1 > x0 and y1 > y0 else None

    def comp(s, cv, mask, rgba, clip, org):
        bb = mask.getbbox()
        if not bb: return
        a = np.asarray(mask.crop(bb), np.float32) / 255
        x0, y0, x1, y1 = bb[0] + org[0], bb[1] + org[1], bb[2] + org[0], bb[3] + org[1]
        if clip is not None: a = a * clip[y0:y1, x0:x1]
        if isinstance(rgba, tuple):
            src = np.array(rgba, np.float32) / 255; al = a * src[3]; rgb = src[:3]
        else:
            r = rgba(x0, y0, x1, y1) / 255; al = a * r[..., 3]; rgb = r[..., :3]
        d = cv[y0:y1, x0:x1]
        d *= (1 - al)[..., None]; d[..., :3] += al[..., None] * rgb; d[..., 3] += al

    def draw_layers(s, cv, layers, m, cx, clip, override=None):
        h, w = cv.shape[:2]; a, b, c, d, tx, ty = m
        T = lambda p: ((a * p[0] / 20 + c * p[1] / 20 + tx) * SS, (b * p[0] / 20 + d * p[1] / 20 + ty) * SS)
        def tint(col):
            mul, add = cx
            return tuple(min(255, max(0, col[i] * mul[i] / 256 + add[i])) for i in range(4))
        for fs, ls, F, L in layers:
            for k in sorted(F):
                if k > len(fs) and override is None: continue
                P = [[T(p) for p in lp] for lp in s.loops(F[k]) if len(lp) > 2]
                bx = s.box(P, 1, w, h) if P else None
                if not bx: continue
                sz = (bx[2] - bx[0], bx[3] - bx[1]); mask = Image.new('1', sz)
                for lp in P:
                    q = Image.new('1', sz); ImageDraw.Draw(q).polygon([(x - bx[0], y - bx[1]) for x, y in lp], fill=1)
                    mask = ImageChops.logical_xor(mask, q)
                mask = mask.convert('L'); f = ('s', override) if override else fs[k - 1]
                if f[0] == 's': s.comp(cv, mask, tint(f[1]), clip, bx)
                elif f[0] in 'lr':
                    g = f[1]; A = np.array([[a, c], [b, d]]) @ np.array([[g[0], g[2]], [g[1], g[3]]])
                    o = np.array([a * g[4] + c * g[5] + tx, b * g[4] + d * g[5] + ty])
                    if abs(np.linalg.det(A)) < 1e-12: continue
                    I = np.linalg.inv(A); gr = f[2]
                    def paint(x0, y0, x1, y1):
                        Y, X = np.mgrid[y0:y1, x0:x1]; X = (X + .5) / SS - o[0]; Y = (Y + .5) / SS - o[1]
                        u = (I[0, 0] * X + I[0, 1] * Y) * 20 / 16384; vv = (I[1, 0] * X + I[1, 1] * Y) * 20 / 16384
                        r = (u + 1) / 2 if f[0] == 'l' else np.sqrt(u * u + vv * vv)
                        r = np.clip(r, 0, 1) * 255; xs = [z[0] for z in gr]
                        cs = [tint(z[1]) for z in gr]
                        return np.stack([np.interp(r, xs, [q[i] for q in cs]) for i in range(4)], -1)
                    s.comp(cv, mask, paint, clip, bx)
                else:
                    bm = s.bitmap(f[1])
                    if bm is None: continue
                    g = f[2]; A = np.array([[a, c], [b, d]]) @ np.array([[g[0], g[2]], [g[1], g[3]]]) / 20
                    o = np.array([a * g[4] + c * g[5] + tx, b * g[4] + d * g[5] + ty]); I = np.linalg.inv(A)
                    def paintb(x0, y0, x1, y1):
                        Y, X = np.mgrid[y0:y1, x0:x1]; X = (X + .5) / SS - o[0]; Y = (Y + .5) / SS - o[1]
                        u = (I[0, 0] * X + I[0, 1] * Y).astype(int) % bm.shape[1]; vv = (I[1, 0] * X + I[1, 1] * Y).astype(int) % bm.shape[0]
                        return bm[vv, u].astype(np.float32)
                    s.comp(cv, mask, paintb, clip, bx)
            for k in sorted(L):
                if k > len(ls): continue
                wd, col = ls[k - 1]
                if not isinstance(col, tuple) or len(col) != 4: continue
                px = max(SS * .8, wd * math.sqrt(abs(a * d - b * c)) * SS); P = [[T(p) for p in e] for e in L[k]]; bx = s.box(P, px, w, h)
                if not bx: continue
                mask = Image.new('L', (bx[2] - bx[0], bx[3] - bx[1])); dr = ImageDraw.Draw(mask)
                for e in P:
                    q = [(x - bx[0], y - bx[1]) for x, y in e]; dr.line(q, fill=255, width=max(1, round(px)), joint='curve')
                    r = px / 2
                    for p in (q[0], q[-1]): dr.ellipse((p[0] - r, p[1] - r, p[0] + r, p[1] + r), fill=255)
                s.comp(cv, mask, tint(col), clip, bx)

    def bitmap(s, i):
        t = s.tag.get(i)
        if t is None or s.code[i] not in (20, 36): return None
        f, w, h = t[2], *struct.unpack_from('<HH', t, 3)
        if f == 5:
            r = np.frombuffer(zlib.decompress(t[7:]), np.uint8).reshape(h, w, 4)
            return np.dstack([r[..., 1:], r[..., :1] if s.code[i] == 36 else np.full((h, w, 1), 255, np.uint8)])
        n = t[7] + 1; r = zlib.decompress(t[8:]); k = 4 if s.code[i] == 36 else 3
        pal = np.frombuffer(r[:n * k], np.uint8).reshape(n, k); st = (w + 3) & ~3
        px = np.frombuffer(r[n * k:], np.uint8).reshape(h, st)[:, :w]; o = pal[px]
        return o if k == 4 else np.dstack([o, np.full((h, w, 1), 255, np.uint8)])

    def font(s, i):
        key = ('font', i)
        if key not in s.cache:
            t = s.tag[i]; fl = t[2]; p = 5 + t[4]; n = struct.unpack_from('<H', t, p)[0]; p += 2; base = p
            wide = fl & 8; sz = 4 if wide else 2; fm = '<I' if wide else '<H'
            off = [struct.unpack_from(fm, t, p + k * sz)[0] for k in range(n + 1)]
            glyph = []
            for k in range(n):
                b = M.B(t, base + off[k]); nf = b.u(4); nl = b.u(4); glyph.append(s.records(b, t, 3, [0], [], nf, nl))
            q = base + off[n]; codes = struct.unpack_from(f'<{n}H', t, q); q += 2 * n; adv = None; asc = 0
            if fl & 128:
                asc = struct.unpack_from('<h', t, q)[0]; q += 6; adv = struct.unpack_from(f'<{n}h', t, q)
            s.cache[key] = (glyph, codes, adv, 20 if s.code[i] == 75 else 1, asc)
        return s.cache[key]

    def glyph(s, cv, font, k, x, y, size, col, m, cx, clip):
        g, _, _, div, _ = s.font(font); z = size / 1024 / div * 20
        mm = [m[0] * z, m[1] * z, m[2] * z, m[3] * z, m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5]]
        s.draw_layers(cv, g[k], mm, cx, clip, override=col)

    def draw(s, cv, i, m=(1, 0, 0, 1, 0, 0), frame=1, cx=((256,) * 4, (0,) * 4), clip=None, names=None, path=''):
        """names: {instance path: frame number | None(hide)}"""
        names = names or {}; c = s.code.get(i)
        if c in (2, 22, 32, 83): s.draw_layers(cv, s.shape(i), m, cx, clip)
        elif c == 46: s.draw_layers(cv, s.morph(i, names.get('ratio', 0)), m, cx, clip)
        elif c in (11, 33):
            t = s.tag[i]; b = M.B(t, 2); M.rect(b); tm = M.matrix(b); gb, ab = t[b.o], t[b.o + 1]; b.p += 16
            mm = mul(m, tm); x = y = 0; f = None; h = 12; col = (0, 0, 0, 255)
            while True:
                b.al()
                if b.u(1) == 0: break
                b.u(3); hf, hc, hy, hx = b.u(1), b.u(1), b.u(1), b.u(1)
                if hf: f = struct.unpack_from('<H', t, b.o)[0]; b.p += 16
                if hc:
                    n = 4 if c == 33 else 3; col = tuple(t[b.o:b.o + n]); col += (255,) * (4 - n); b.p += 8 * n
                if hx: x = struct.unpack_from('<h', t, b.o)[0] / 20; b.p += 16
                if hy: y = struct.unpack_from('<h', t, b.o)[0] / 20; b.p += 16
                if hf: h = struct.unpack_from('<H', t, b.o)[0] / 20; b.p += 16
                n = t[b.o]; b.p += 8
                for _ in range(n):
                    g = b.u(gb); a = b.s(ab); s.glyph(cv, f, g, x, y, h, col, mm, cx, clip); x += a / 20
        elif c == 37: s.edit(cv, i, m, cx, clip, path)
        elif c == 34:
            t = s.tag[i]; p = 5
            while t[p]:
                fl = t[p]; cid, dep = struct.unpack_from('<HH', t, p + 1); b = M.B(t, p + 5); bm = M.matrix(b); bc = M.cx(b); p = b.o
                if fl & 16: p += 1 + 0; raise SystemExit('button filters unsupported')
                if fl & 32: p += 1
                if fl & (2 if names.get(path + '!over') else 1): s.draw(cv, cid, mul(m, bm), 1, mcx(cx, bc), clip, names, path)
        elif c == 39: s.frames(cv, s.sprites[i], m, frame, cx, clip, names, path)

    def frames(s, cv, fr, m, frame, cx, clip, names, path):
        dl = {}
        for f in fr[:frame]:
            for o in f:
                if 'rm' in o: dl.pop(o['d'], None)
                elif 'd' in o:
                    q = dict(dl.get(o['d'], {})) if o['move'] else {}
                    q.update(o); dl[o['d']] = q
        clips = []
        for dep in sorted(dl):
            o = dl[dep]; clips = [k for k in clips if k[0] >= dep]; n = o.get('n'); pp = path + '/' + n if n else path + f'/#{o.get("id")}'
            fnum = names.get(pp, 1)
            if fnum is None: continue
            mm = mul(m, o.get('m', (1, 0, 0, 1, 0, 0)))
            if 'clip' in o:
                k = np.zeros_like(cv); s.draw(k, o['id'], mm, fnum, clip=None); clips.append((o['clip'], (k[..., 3] > .5).astype(np.float32))); continue
            cl = clip
            for _, k in clips: cl = k if cl is None else cl * k
            if s.code.get(o['id']) == 46: names = {**names, 'ratio': o.get('ratio', 0)}
            s.draw(cv, o['id'], mm, fnum, mcx(cx, o['cx']) if 'cx' in o else cx, cl, names, pp)

    def edit_info(s, i):
        t = s.tag[i]; b = M.B(t, 2); r = M.rect(b); f1, f2 = t[b.o], t[b.o + 1]; p = b.o + 2; font = None; h = 12; col = (0, 0, 0, 255); al = 0
        if f1 & 1: font = struct.unpack_from('<H', t, p)[0]; p += 2
        if f2 & 128: e = t.index(0, p); p = e + 1
        if f1 & 1: h = struct.unpack_from('<H', t, p)[0] / 20; p += 2
        if f1 & 4: col = tuple(t[p:p + 4]); p += 4
        if f1 & 2: p += 2
        if f2 & 32: al = t[p]; p += 9
        e = t.index(0, p); p = e + 1; txt = ''
        if f1 & 128: e = t.index(0, p); txt = t[p:e].decode('utf8', 'replace')
        return dict(rect=r, font=font, h=h, col=col, align=al, text=txt, html=bool(f2 & 2))

    def edit(s, cv, i, m, cx, clip, path):
        e = s.edit_info(i); txt = s.text_override.get(path, None)
        if txt is None:
            import re; txt = re.sub('<[^>]+>', '', e['text'])
        if not txt or e['font'] not in s.tag: return
        g, codes, adv, div, asc = s.font(e['font']); z = e['h'] / 1024 / div
        ks = [codes.index(ord(ch)) for ch in txt if ord(ch) in codes]; w = sum(adv[k] for k in ks) * z
        x0, x1, y0, _ = e['rect']; x = x0 + 2 if e['align'] in (0, 3) else x1 - 2 - w if e['align'] == 1 else (x0 + x1 - w) / 2
        for k in ks: s.glyph(cv, e['font'], k, x, y0 + 2 + asc * z, e['h'], e['col'], m, cx, clip); x += adv[k] * z


def mul(a, b):
    return (a[0] * b[0] + a[2] * b[1], a[1] * b[0] + a[3] * b[1], a[0] * b[2] + a[2] * b[3], a[1] * b[2] + a[3] * b[3],
            a[0] * b[4] + a[2] * b[5] + a[4], a[1] * b[4] + a[3] * b[5] + a[5])


def mcx(a, b): return [a[0][i] * b[0][i] / 256 for i in range(4)], [a[1][i] + b[1][i] * a[0][i] / 256 for i in range(4)]


def canvas(w, h): return np.zeros((int(h) * SS, int(w) * SS, 4), np.float32)


def finish(cv):
    h, w = cv.shape[:2]; r = cv.reshape(h // SS, SS, w // SS, SS, 4).mean((1, 3)); a = r[..., 3:]
    r = np.concatenate([np.where(a > 1e-4, r[..., :3] / np.maximum(a, 1e-4), 0), a], -1)
    return Image.fromarray((np.clip(r, 0, 1) * 255 + .5).astype(np.uint8), 'RGBA')


