"""Runs the ORIGINAL Run.swf bytecode next to source/run_core.c and compares them.
usage: compare_with_swf.py Run.swf librun.so [physics|draw|anim|infinite|all]"""
import sys, os, math, struct, ctypes, random, pathlib
os.environ['RUN_SWF'] = sys.argv[1]
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / 'tools'))
from parse_run_full import ABC, abc
from run_disasm import disasm
A = ABC(abc[0])
SL = {b['method']: {t['slot']: LNAME(t['name']) for t in b['traits'] if t['kind'] == 0} for b in A.bodies} if 0 else {}
class U:  # undefined
    def __bool__(s): return False
    def __repr__(s): return 'undefined'
UNDEF = U()
class ASError(Exception): pass
LN = [None] * len(A.names)
for i, n in enumerate(A.names):
    if n and n[0] in (7, 13): LN[i] = A.strings[n[1][1]]
    elif n and n[0] in (9, 14): LN[i] = A.strings[n[1][0]]
RT = [bool(n and n[0] in (27, 28)) for n in A.names]
CODE = {}; RETI = {}; PARI = {}
for b in A.bodies:
    m = b['method']; SL[m] = {t['slot']: LN[t['name']] for t in b['traits'] if t['kind'] == 0}; RETI[m] = A.name(A.methods[m]['returntype']) == 'int'; PARI[m] = [k for k, p in enumerate(A.methods[m]['params']) if A.name(p) == 'int']
for b in A.bodies:
    ins = []
    for off, n, ar in disasm(A, b['code']):
        if n == 'lookupswitch': d, l = ar.split(' ', 1); v = (int(d), eval(l))
        elif n == 'pushstring': v = A.strings[int(ar.split(':')[0])]
        elif n == 'pushint': x = A.ints[int(ar.split(':')[0])] & 0xFFFFFFFF; v = x - (1 << 32) if x >> 31 else x
        elif n == 'pushdouble': v = A.doubles[int(ar.split(':')[0])]
        elif n == 'pushuint': v = A.uints[int(ar)]
        elif n == 'pushbyte': x = int(ar); v = x - 256 if x > 127 else x
        elif n == 'pushshort': x = int(ar) & 0xFFFF; v = x - 65536 if x > 32767 else x
        else:
            if n[:8] in ('getlocal', 'setlocal') and len(n) > 8: ar = n[8:]; n = n[:8]
            parts = ar.split(' ') if ar else []; v = tuple(int(q.split(':')[0]) for q in parts if q.split(':')[0].lstrip('-').isdigit())
        ins.append((off, n, v))
    CODE[b['method']] = (ins, {o[0]: i for i, o in enumerate(ins)}, b)
OPT = lambda m: [{3: lambda v: (A.ints[v] ^ (1 << 31)) - (1 << 31) if A.ints[v] < 1 << 32 else A.ints[v], 6: lambda v: A.doubles[v], 11: lambda v: True, 10: lambda v: False, 12: lambda v: None, 1: lambda v: A.strings[v]}.get(k, lambda v: 0)(v) for v, k in A.methods[m]['opts']]
def defval(t):
    if t.get('vindex'):
        k, v = t['vkind'], t['vindex']
        if k == 3: x = A.ints[v] & 0xFFFFFFFF; return x - (1 << 32) if x >> 31 else x
        return {6: lambda: A.doubles[v], 1: lambda: A.strings[v], 11: lambda: True, 10: lambda: False, 12: lambda: None}[k]()
    ty = A.name(t['typename'])
    return 0 if ty in ('int', 'uint') else math.nan if ty == 'Number' else False if ty == 'Boolean' else None
class Cls:
    def __init__(s, i):
        inst = A.instances[i]; s.i = i; s.name = LN[inst['name']]; s.sup = LN[inst['super']]; s.p = {}; s.m = {}; s.slots = []; s.sm = {}
        for t in inst['traits']:
            if t['kind'] in (0, 6): s.slots.append((LN[t['name']], t))
            else: s.m[LN[t['name']]] = t['method']
        for t in A.classes[i]['traits']:
            if t['kind'] in (0, 6): s.p[LN[t['name']]] = defval(t)
            else: s.sm[LN[t['name']]] = t['method']
        s.sints = {LN[t['name']] for t in A.classes[i]['traits'] if t['kind'] in (0, 6) and A.name(t['typename']) == 'int'}; s._c = s._i = s._m = None
    def chain(s):
        if s._c is None:
            s._c = []; c = s
            while c: s._c.append(c); c = CL.get(c.sup)
        return s._c
    def ints(s):
        if s._i is None: s._i = {q for k in s.chain() for q, t in k.slots if A.name(t['typename']) == 'int'}
        return s._i
    def meths(s):
        if s._m is None: s._m = {n: (m, k) for k in s.chain()[::-1] for n, m in k.m.items()}
        return s._m
class AO:
    def __init__(s, c):
        s.c = c; s.p = {}
        for k in c.chain():
            for n, t in k.slots: s.p[n] = defval(t)
    def meth(s, n): return s.c.meths().get(n)
class Dyn:
    def __init__(s, **k): s.p = k
CL = {}
for i in range(13 + 1): c = Cls(i); CL[c.name] = c
c = Cls(55); CL[c.name] = c
i32 = lambda v: 0 if v is UNDEF or v is None or v != v or abs(v) == math.inf else ((int(v) & 0xFFFFFFFF) ^ (1 << 31)) - (1 << 31)
SEED = [1]
def rnd(): SEED[0] = (SEED[0] * 1103515245 + 12345) & 0x7FFFFFFF; return SEED[0] / 2147483648.0
def num(v): return math.nan if v is UNDEF else 0 if v is None else v
MATH = dict(PI=math.pi, abs=lambda x: abs(num(x)), floor=lambda x: math.floor(x) if x == x else x, sqrt=math.sqrt, sin=math.sin, cos=math.cos, pow=math.pow, random=rnd,
            round=lambda x: math.floor(x + .5), max=lambda *a: max(a), min=lambda *a: min(a))
class Gfx:
    def __init__(s): s.q = []
    def clear(s): s.q = []
    def beginFill(s, c, a=1): s.c = (int(c) & 0xFFFFFF, a); s.v = []
    def lineStyle(s): pass
    def moveTo(s, x, y): s.v = [(x, y)]
    def lineTo(s, x, y): s.v.append((x, y))
    def endFill(s): s.q.append((s.c, s.v[:4]))
class Clip:
    def __init__(s, n=18): s.totalFrames = n; s.currentFrame = 1; s.scaleX = s.scaleY = 1; s.visible = True; s.rotation = 0; s.graphics = Gfx(); s.parent = None
    def gotoAndStop(s, f): s.currentFrame = max(1, min(s.totalFrames, int(f)))
class Point:
    def __init__(s, x=0, y=0): s.x = x; s.y = y
class RE:
    def __init__(s, r): import re; s.r = re.compile(r)
    def exec(s, x): m = s.r.match(x); return [m[0], *m.groups()] if m else None
G = dict(Math=MATH, trace=lambda *a: None, isNaN=lambda x: x != x, parseInt=lambda s, b=10: int(s, b), int=i32, Number=num)
def has(o, n): return n in o.p or (isinstance(o, AO) and o.meth(n) is not None) or (isinstance(o, Cls) and n in o.sm)
def get(o, n):
    if o is UNDEF or o is None: raise ASError(f'1010 {n}')
    if isinstance(o, list):
        if n == 'length': return len(o)
        if isinstance(n, float) and n == int(n): n = int(n)
        return o[n] if isinstance(n, int) and 0 <= n < len(o) else UNDEF
    if isinstance(o, str): return len(o)
    if isinstance(o, dict): return o.get(n, UNDEF)
    if hasattr(o, 'p') and n in o.p: return o.p[n]
    if isinstance(o, AO) and n in ('x', 'y', 'scaleX', 'scaleY'): return 0
    return getattr(o, n, UNDEF)
def put(o, n, v):
    if o is UNDEF or o is None: raise ASError(f'1010 set {n}')
    if isinstance(o, list):
        if n == 'length': del o[v:]; o.extend([UNDEF] * (v - len(o))); return
        n = int(n)
        if n >= len(o): o.extend([UNDEF] * (n + 1 - len(o)))
        o[n] = v
    elif isinstance(o, dict): o[n] = v
    elif hasattr(o, 'p'):
        if isinstance(o, AO):
            if n in o.c.ints(): v = i32(v)
        elif isinstance(o, Cls):
            if n in o.sints: v = i32(v)
        o.p[n] = v
    else: setattr(o, n, v)
def new(c, *a):
    if isinstance(c, str):
        if c in CL: c = CL[c]
        elif c == 'Array': return list(a) if len(a) != 1 else [UNDEF] * int(a[0])
        elif c == 'Point': return Point(*a)
        elif c == 'RegExp': return RE(a[0])
        else: return Dyn()
    o = AO(c); run(A.instances[c.i]['iinit'], o, a, c); return o
def call(o, n, a):
    if isinstance(o, AO):
        m = o.meth(n)
        if m: return run(m[0], o, a, m[1])
        return None  # display-list calls such as addChild
    if isinstance(o, Cls): return run(o.sm[n], o, a, o)
    if o is UNDEF or o is None: raise ASError('1009 ' + n)
    if isinstance(o, str): return o[int(a[0])] if n == 'charAt' else None
    f = o.get(n) if isinstance(o, dict) else getattr(o, n, None) or getattr(o, 'p', {}).get(n)
    return f(*a)
def add(x, y): return str(x) + str(y) if isinstance(x, str) or isinstance(y, str) else num(x) + num(y)
def div(x, y):
    x, y = num(x), num(y)
    return x / y if y else math.nan if x == 0 or x != x else math.copysign(math.inf, x) * math.copysign(1, y)
def eq(x, y):
    if x is UNDEF: x = None
    if y is UNDEF: y = None
    return x is y if x is None or y is None or isinstance(x, (AO, Cls)) else x == y
CMP = dict(ifeq=eq, ifstricteq=eq, ifne=lambda x, y: not eq(x, y), ifstrictne=lambda x, y: not eq(x, y), iflt=lambda x, y: x < y, ifle=lambda x, y: x <= y, ifgt=lambda x, y: x > y, ifge=lambda x, y: x >= y,
           ifnlt=lambda x, y: not x < y, ifnle=lambda x, y: not x <= y, ifngt=lambda x, y: not x > y, ifnge=lambda x, y: not x >= y)
OPS = dict(add=add, subtract=lambda x, y: num(x) - num(y), multiply=lambda x, y: num(x) * num(y), divide=div, modulo=lambda x, y: math.fmod(x, y), equals=eq, strictequals=eq,
           lessthan=lambda x, y: x < y, lessequals=lambda x, y: x <= y, greaterthan=lambda x, y: x > y, greaterequals=lambda x, y: x >= y, bitand=lambda x, y: i32(i32(x) & i32(y)), bitor=lambda x, y: i32(i32(x) | i32(y)),
           lshift=lambda x, y: i32(i32(x) << (i32(y) & 31)), rshift=lambda x, y: i32(x) >> (i32(y) & 31))
NOPS = {'label', 'nop', 'kill', 'coerce', 'coerce_a', 'coerce_s', 'convert_s', 'convert_o', 'debug', 'debugline', 'debugfile'}
truth = lambda v: not (v is None or v is UNDEF or v is False or v == 0 or v != v or v == '')
def run(m, this, args, cls):
    ins, at, body = CODE[m]; M = A.methods[m]; args = list(args); o = OPT(m); np = len(M['params'])
    while len(args) < np: args.append(o[len(args) - (np - len(o))])
    for k in PARI[m]: args[k] = i32(args[k])
    R = [this] + args + [UNDEF] * (body['local'] - 1 - np); st = []; sc = []; base = cls.chain(); pc = 0
    slotn = SL[m]
    def popn(k):
        if not k: return []
        r = st[-k:]; del st[-k:]; return r
    def nm(i): return st.pop() if RT[i] else LN[i]
    def find(n):
        for q in reversed(sc):
            if hasattr(q, 'p') and has(q, n): return q
        for q in base:
            if has(q, n): return q
        if n in CL: return CL
        return this if isinstance(this, AO) and n not in G and n not in ('Array', 'Point', 'Error', 'Sprite') and n[0].islower() else G
    while True:
        off, n, v = ins[pc]; pc += 1
        try:
            if n == 'getlocal': st.append(R[v[0]])
            elif n == 'setlocal': R[v[0]] = st.pop()
            elif n == 'getproperty': k = nm(v[0]); st.append(get(st.pop(), k))
            elif n == 'getlex':
                k = LN[v[0]]; q = find(k); st.append(CL[k] if q is CL else get(q, k))
                if st[-1] is UNDEF and q is G: st[-1] = k
            elif n in NOPS: pass
            elif n in OPS: y = st.pop(); st.append(OPS[n](st.pop(), y))
            elif n in CMP:
                y = st.pop(); x = st.pop()
                if CMP[n](x, y): pc = at[v[0]]
            elif n == 'iftrue':
                if truth(st.pop()): pc = at[v[0]]
            elif n == 'iffalse':
                if not truth(st.pop()): pc = at[v[0]]
            elif n == 'jump': pc = at[v[0]]
            elif n == 'getproperty': k = nm(v[0]); st.append(get(st.pop(), k))
            elif n in ('setproperty', 'initproperty'): x = st.pop(); k = nm(v[0]); put(st.pop(), k, x)
            elif n in ('findproperty', 'findpropstrict'): st.append(find(nm(v[0])))
            elif n == 'getlex':
                k = LN[v[0]]; q = find(k); st.append(CL[k] if q is CL else get(q, k))
                if st[-1] is UNDEF and q is G: st[-1] = k
            elif n[:5] == 'pushs' and n == 'pushscope': sc.append(st.pop())
            elif n in ('pushbyte', 'pushshort', 'pushint', 'pushdouble', 'pushstring', 'pushuint'): st.append(v)
            elif n == 'pushtrue': st.append(True)
            elif n == 'pushfalse': st.append(False)
            elif n == 'pushnull': st.append(None)
            elif n == 'pushnan': st.append(math.nan)
            elif n in ('callproperty', 'callpropvoid', 'callproplex'):
                a = popn(v[1]); k = nm(v[0]); r = call(st.pop(), k, a)
                if n != 'callpropvoid': st.append(r)
            elif n == 'constructprop': a = popn(v[1]); k = nm(v[0]); st.pop(); st.append(new(k, *a))
            elif n == 'construct': a = popn(v[0]); st.append(new(st.pop(), *a))
            elif n == 'constructsuper':
                a = popn(v[0]); st.pop(); s = CL.get(cls.sup)
                if s: run(A.instances[s.i]['iinit'], this, a, s)
            elif n == 'newarray': st.append(popn(v[0]))
            elif n == 'dup': st.append(st[-1])
            elif n == 'swap': st[-1], st[-2] = st[-2], st[-1]
            elif n == 'pop': st.pop()
            elif n == 'popscope': sc.pop()
            elif n in ('newactivation', 'newcatch'): st.append(Dyn(**{q: 0 for q in slotn.values()}))
            elif n == 'getscopeobject': st.append(sc[v[0]])
            elif n == 'getslot': st.append(st.pop().p[slotn.get(v[0], v[0])])
            elif n == 'setslot': x = st.pop(); st.pop().p[slotn.get(v[0], v[0])] = x
            elif n in ('convert_i', 'coerce_i'): st[-1] = i32(st[-1])
            elif n == 'convert_u': st[-1] = i32(st[-1]) & 0xFFFFFFFF
            elif n in ('convert_d', 'coerce_d'): st[-1] = num(st[-1])
            elif n == 'convert_b': st[-1] = truth(st[-1])
            elif n == 'not': st[-1] = not truth(st[-1])
            elif n == 'negate': st[-1] = -st[-1]
            elif n in ('increment', 'increment_i'): st[-1] += 1
            elif n in ('decrement', 'decrement_i'): st[-1] -= 1
            elif n == 'inclocal_i': R[v[0]] += 1
            elif n == 'declocal_i': R[v[0]] -= 1
            elif n == 'hasnext2':
                i = R[v[1]]; i = 0 if i is UNDEF else i; ok = R[v[0]] is not None and i < len(R[v[0]]); R[v[1]] = i + 1 if ok else 0; st.append(ok)
            elif n == 'nextvalue': i = st.pop(); st.append(st.pop()[i - 1])
            elif n == 'lookupswitch': i = st.pop(); pc = at[v[1][i] if 0 <= i < len(v[1]) else v[0]]
            elif n == 'returnvoid': return UNDEF
            elif n == 'returnvalue': r = st.pop(); return i32(r) if RETI[m] else r
            elif n in ('label', 'nop', 'kill', 'coerce', 'coerce_a', 'coerce_s', 'convert_s', 'convert_o') or n.startswith('debug'): pass
            else: raise NotImplementedError(n)
        except ASError:
            h = next((e for e in body['exceptions'] if e[0] <= off < e[1]), None)
            if not h: raise
            st = ['err']; sc = []; pc = at[h[2]]
for c in list(CL.values()):
    if c.i in (0, 1, 5, 6, 7, 8, 9, 13, 55): run(A.classes[c.i]['cinit'], c, [], c)

# ------------------------------------------------------------------ the C engine
D = ctypes.c_double; I = ctypes.c_int
class V(ctypes.Structure): _fields_ = [(k, D) for k in 'xyz']
class RG(ctypes.Structure):
    _fields_ = [('cell', ctypes.c_uint8 * 6 * 6 * 202), ('segs', I), ('color', ctypes.c_uint32), ('deaths', I), ('p', V), ('v', V)] + [(k, D) for k in ('max_fwd', 'max_side', 'side_stop', 'jump', 'gravity')] + \
        [(k, I) for k in ('rot', 'rot_to', 'rot_raw')] + [(k, D) for k in ('rot_t', 'angle', 'star_angle')] + [('pending', I), ('normal', V), ('ground_t', D), ('jump_t', D), ('jump_held', I)] + \
        [(k, D) for k in ('to_x', 'to_y', 'from_x', 'from_y')] + [('cam', V), ('placed', I)]
class RQ(ctypes.Structure): _fields_ = [('x', ctypes.c_float * 4), ('y', ctypes.c_float * 4), ('rgb', ctypes.c_uint32), ('alpha', ctypes.c_float), ('front', I)]
class RA(ctypes.Structure): _fields_ = [('frames', I * 6), ('skater', I), ('t', D), ('prev_t', D), ('delay', D), ('dir', I), ('jumping', I), ('clip', I), ('flip', I), ('frame', I), ('cur', I * 6)]
L = ctypes.CDLL(sys.argv[2]); EM = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.POINTER(RQ)); RF = ctypes.CFUNCTYPE(D)
L.rc_step.argtypes = [ctypes.POINTER(RG), D, I, I, I]; L.rc_load_infinite.argtypes = [ctypes.POINTER(RG), D]; L.rc_anim_step.argtypes = [ctypes.POINTER(RA), D, I, D, D, D]
cseed = [1]
def crnd(): cseed[0] = (cseed[0] * 1103515245 + 12345) & 0x7FFFFFFF; return cseed[0] / 2147483648.0
_keep = RF(crnd); ctypes.c_void_p.in_dll(L, 'rc_random').value = ctypes.cast(_keep, ctypes.c_void_p).value
class Keys:
    d = set()
    def isDown(s, k): return k in s.d
    def clearAll(s): pass
S68 = CL['_-68']; S68.p['_-7Y'] = Keys(); S68.p['_-4X'] = Clip()
LEV = next([x.split('|')[0] for x in A.strings if 0] or [] for _ in [0])
def find_levels():
    for b in A.bodies:
        q = [(n, v) for _, n, v in CODE[b['method']][0]]
        for k in range(50, len(q)):
            if q[k] == ('newarray', (50,)) and q[k + 1][0] == 'initproperty' and LN[q[k + 1][1][0]] == 'advLevels': return [v for _, v in q[k - 50:k]]
LEV = find_levels(); COL = [v for v in (A.strings[i] for i in range(1, len(A.strings))) if 0]
def find_colours():
    for b in A.bodies:
        q = [(n, v) for _, n, v in CODE[b['method']][0]]
        for k in range(50, len(q)):
            if q[k][0] in ('constructprop',) and q[k][1][1] == 50 and all(x[0] == 'pushstring' for x in q[k - 50:k]): return [v for _, v in q[k - 50:k]]
COL = find_colours()
def cload(g, i):
    s = LEV[i].split('|')[0][2:]; n = len(s) // 4; w = (ctypes.c_uint16 * n)(*[int(s[k * 4:k * 4 + 4], 16) for k in range(n)]); L.rc_load_words(ctypes.byref(g), w, n, int(COL[i][3:], 16))
FR = {0: (18, 15, 18, 15, 0, 0), 5: (18, 15, 18, 15, 18, 15), 7: (22, 15, 22, 15, 0, 0)}
def character(k):
    clips = [Clip(n) for n in FR[k] if n]; an = new('_-19' if k == 7 else '_-O', clips); pl = new('_-1o', an, 630, 330, -445, 890, 500, 500) if k == 7 else new('_-1o', an)
    S68.p['_-47'] = pl; a = RA(); L.rc_anim_init(ctypes.byref(a), (I * 6)(*FR[k]), int(k == 7)); return clips, an, pl, a
def setup(k):
    r = character(k); g = RG(); L.rc_init(ctypes.byref(g)); L.rc_set_character(ctypes.byref(g), int(k == 7)); return (*r, g)
def state(lv, pl, g, angle):
    p, l = pl.p, lv.p; T = l['_-4T'].p
    a = [p['x'], p['y'], p['z'], p['_-6-'], p['_-7s'], p['_-5F'], l['_-36'], l['_-4z'], l['_-0X'], T['x'], T['y'], T['z'], l['_-6F'], l['var'], int(l['_-1v']), angle, lv.p['deaths']]
    c = [g.p.x, g.p.y, g.p.z, g.v.x, g.v.y, g.v.z, g.rot, g.rot_t, g.pending, g.normal.x, g.normal.y, g.normal.z, g.ground_t, g.jump_t, g.jump_held, g.angle, g.deaths]
    return a, c
def compare_draw(back, front, g, ing):
    got = []
    def em(_, q): q = q[0]; got.append((q.front, q.rgb, q.alpha, [(q.x[i], q.y[i]) for i in range(4)]))
    cb = EM(em); L.rc_draw(ctypes.byref(g), int(ing), cb, None); tot = 0
    for f, gr in ((0, back), (1, front)):
        want = [(c, al, v) for (c, al), v in gr.graphics.q if c]; have = [q[1:] for q in got if q[0] == f]
        key = lambda q: (q[0], round(q[1], 2), sorted((round(x, 1), round(y, 1)) for x, y in q[2]))
        if len(want) != len(have): return f'layer {f}: {len(want)} polygons in Flash, {len(have)} in C'
        pool = list(have)
        for c, al, v in want:
            m = next((h for h in pool if h[0] == c and abs(h[1] - al) < 1e-3 and all(min(abs(x - a) + abs(y - b) for a, b in h[2]) < 1e-2 + abs(x) * 1e-4 + abs(y) * 1e-4 for x, y in v)), None)
            if not m: return f'layer {f}: no match for {c:06x} {al} {v}'
            pool.remove(m); tot += 1
    return tot
BUDGET = 4.0
def play(job):
    lev, k, seed, steps, draw = job; rng = random.Random(seed); clips, an, pl, a, g = setup(k); back, front = Clip(), Clip(); S68.p['_-4X'] = Clip()
    if lev >= 0: lv = new('_-68', LEV[lev] + COL[lev] if LEV[lev].count('|') == 1 else LEV[lev] + '|' + COL[lev], back, front); cload(g, lev)
    else: SEED[0] = cseed[0] = seed + 1; lv = new('_-6U', -lev, back, front); L.rc_load_infinite(ctypes.byref(g), -lev)
    G6 = lv.p['_-7y']
    if len(G6) != g.segs or lv.p['_-F'] != g.color or any(G6[s][r][c] != g.cell[s][r][c] for s in range(g.segs) for r in range(6) for c in range(6)): return job, 'level data differs', {}
    st = dict(steps=0, rot=0, deaths=0, polys=0, jumps=0, done=0); hold = 0; keys = set(); scale = rng.choice([1, 1.1, 1.5, 2])
    if seed % 8: pl.p['z'] = g.p.z = rng.uniform(-200, g.segs * 75.0)
    import time; end = time.time() + BUDGET
    for n in range(steps):
        if time.time() > end: break
        if hold <= 0:
            hold = rng.randint(2, 40); keys = set(x for x, p in ((37, .35), (39, .35), (32, .5)) if rng.random() < p)
        hold -= 1; Keys.d = keys; dt = min(.02, scale / 60) if rng.random() < .9 else rng.uniform(.001, .02)
        d0 = g.deaths; r0 = g.rot; call(lv, '_-3B', [dt]); L.rc_step(ctypes.byref(g), dt, int(37 in keys), int(39 in keys), int(32 in keys))
        x, c = state(lv, pl, g, back.rotation); st['steps'] += 1; st['rot'] += g.rot != r0; st['deaths'] += g.deaths != d0; st['jumps'] += g.jump_t == dt
        for q, (u, w) in enumerate(zip(x, c)):
            if abs(u - w) > 1e-6 * max(1, abs(u)): return job, f'step {n}: field {q}: Flash {u!r} C {w!r}', st
        if bool(call(lv, '_-5o', [])) != bool(L.rc_complete(ctypes.byref(g))): return job, 'completion differs', st
        st['done'] += L.rc_complete(ctypes.byref(g))
        if draw and n % draw == 0:
            call(lv, 'display', [0, True]); _ = g.rot_t >= .4 and L.rc_anim_step(ctypes.byref(a), 0, int(g.normal.y == 0), g.v.x, g.v.y, g.v.z); r = compare_draw(back, front, g, 1)
            if isinstance(r, str): return job, f'step {n} z={g.p.z} rot_t={g.rot_t}: {r}', st
            st['polys'] += r
        if g.rot_t >= .4:
                call(an, '_-1L', [dt, lv.p['_-4T'].p['y'] == 0, pl.p['_-6-'], pl.p['_-7s'], pl.p['_-5F']]); L.rc_anim_step(ctypes.byref(a), dt, int(g.normal.y == 0), g.v.x, g.v.y, g.v.z); vis = next(i for i, q in enumerate(clips) if q is an.p['_-3f'])
                if (vis, clips[vis].currentFrame, clips[vis].scaleX < 0) != (a.clip, a.frame, bool(a.flip)): return job, f'step {n}: animation Flash {(vis, clips[vis].currentFrame, clips[vis].scaleX)} C {(a.clip, a.frame, a.flip)}', st
    L.rc_reset(ctypes.byref(g), 1); call(lv, '_-1x', [True]); call(lv, 'display', [0, False]); r = compare_draw(back, front, g, 0)
    return job, f'preview: {r}' if isinstance(r, str) else None, st
if __name__ == '__main__':
    from multiprocessing import Pool
    steps = int(sys.argv[3]) if len(sys.argv) > 3 else 1500
    jobs = [(i, (0, 5, 7)[i % 3], i, steps, 15) for i in range(50)] + [(-d, 0, d, steps, 15) for d in (5, 20, 35, 50, 65, 80, 90, 99, 100)]
    bad = 0; tot = {}
    with Pool(7) as p:
        for job, err, st in p.imap_unordered(play, jobs):
            for k, v in st.items(): tot[k] = tot.get(k, 0) + v
            if err:
                bad += 1
                if bad < 9: print('DIFF', job, err, st, flush=True)
    print('levels compared', len(jobs), 'different', bad, 'totals', tot); sys.exit(bad > 0)
