"""Dump SWF structure: symbols, sprites, root timeline."""
import struct, zlib, sys, collections
d = open(sys.argv[1],'rb').read(); d = d[:8]+zlib.decompress(d[8:])
class B:
    def __init__(s,b,p=0): s.b=b; s.p=p*8
    def u(s,n):
        v=0
        for _ in range(n): v=v<<1|(s.b[s.p>>3]>>(7-(s.p&7))&1); s.p+=1
        return v
    def s(s,n):
        v=s.u(n); return v-(1<<n) if n and v>>(n-1) else v
    def al(s): s.p=(s.p+7)&~7
    @property
    def o(s): s.al(); return s.p>>3
def rect(b): n=b.u(5); r=[b.s(n)/20 for _ in range(4)]; b.al(); return r
def matrix(b):
    sx=sy=1; r0=r1=0
    if b.u(1): n=b.u(5); sx=b.s(n)/65536; sy=b.s(n)/65536
    if b.u(1): n=b.u(5); r0=b.s(n)/65536; r1=b.s(n)/65536
    n=b.u(5); tx=b.s(n)/20; ty=b.s(n)/20; b.al()
    return [round(x,4) for x in (sx,r0,r1,sy,tx,ty)]
def cx(b):
    a,m=b.u(1),b.u(1); n=b.u(4); mul=[256]*4; add=[0]*4
    if m: mul=[b.s(n) for _ in range(4)]
    if a: add=[b.s(n) for _ in range(4)]
    b.al(); return mul,add
def tags(b,p):
    while p<len(b):
        h=struct.unpack_from('<H',b,p)[0]; p+=2; c,n=h>>6,h&63
        if n==63: n=struct.unpack_from('<I',b,p)[0]; p+=4
        yield c,b[p:p+n]; p+=n
        if c==0: return
names={2:'Shape',22:'Shape2',32:'Shape3',83:'Shape4',39:'Sprite',34:'Button2',11:'Text',33:'Text2',37:'EditText',20:'Lossless',36:'Lossless2',6:'Jpeg',21:'Jpeg2',35:'Jpeg3',14:'Sound',10:'Font',48:'Font2',75:'Font3',46:'Morph',84:'Morph2',7:'Button'}
kind={}; sprites={}; sym={}; bounds={}; texts={}
def place(c,t):
    f=t[0]; p=1; f3=0
    if c==70: f3=t[1]; p=2
    dep=struct.unpack_from('<H',t,p)[0]; p+=2; o={'d':dep,'move':f&1}
    if f3&8 or (f3&16 and f&2): e=t.index(0,p); p=e+1
    if f&2: o['id']=struct.unpack_from('<H',t,p)[0]; p+=2
    if f&4: b=B(t,p); o['m']=matrix(b); p=b.o
    if f&8: b=B(t,p); o['cx']=cx(b); p=b.o
    if f&16: o['ratio']=struct.unpack_from('<H',t,p)[0]; p+=2
    if f&32: e=t.index(0,p); o['n']=t[p:e].decode('latin1'); p=e+1
    if f&64: o['clip']=struct.unpack_from('<H',t,p)[0]; p+=2
    if f3&1: o['filters']=1
    return o
def timeline(b,p):
    fr=[]; cur=[]; 
    for c,t in tags(b,p):
        if c in(26,70): cur.append(place(c,t))
        elif c==28: cur.append({'d':struct.unpack_from('<H',t)[0],'rm':1})
        elif c==5: cur.append({'d':struct.unpack_from('<H',t,2)[0],'rm':1})
        elif c==43: cur.append({'label':t.rstrip(b'\0').decode('latin1')})
        elif c==1: fr.append(cur); cur=[]
    return fr
start=B(d,8); stage=rect(start); start=start.o+4
if __name__=='__main__':
    print('stage',stage,'fps',d[start-3],'frames',struct.unpack_from('<H',d,start-2)[0])
    for c,t in tags(d,start):
        if c in names and len(t)>=2:
            i=struct.unpack_from('<H',t)[0]; kind[i]=names[c]
            if c in(2,22,32,83): bounds[i]=rect(B(t,2))
            if c==39: sprites[i]=timeline(t,4)
            if c==37: b=B(t,2); bounds[i]=rect(b); texts[i]=t[b.o:].decode('latin1')[-90:]
        if c==76:
            n=struct.unpack_from('<H',t)[0]; p=2
            for _ in range(n):
                i=struct.unpack_from('<H',t,p)[0]; e=t.index(0,p+2); sym[i]=t[p+2:e].decode(); p=e+1
    print('kinds',collections.Counter(kind.values()))
    def show(fr,lim=99):
        for k,f in enumerate(fr[:lim]):
            for o in f: print(f'   f{k+1}',{a:v for a,v in o.items() if not(a=='move' and v==0)}, kind.get(o.get('id')), sym.get(o.get('id'),''), bounds.get(o.get('id'),''))
    print('ROOT'); show(timeline(d,start))
    print('SYMBOLS'); [print(i,sym[i],kind.get(i),len(sprites.get(i,[]))) for i in sorted(sym)]
