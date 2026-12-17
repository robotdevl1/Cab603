#!/usr/bin/env python3
"""The Android app's launcher icon: our own pixel-art rev counter (64 x 64 pixels:
a chrome rim, a 0-9 dial red from 7, the needle just into the red, an amber
gear "2") on a carbon-weave background. Writes the adaptive icon's two vector
drawables, one square per pixel, so the icon is sharp at every size.

    tools/dev/make_icon.py                  # writes android/app/src/main/res/drawable/ic_{background,tacho}.xml
    tools/dev/make_icon.py --preview F.ppm  # also the icon as Android shows it (the 108 dp square, one pixel a unit: 104 x 104)

The dial (63 px across) sits at 20..84 of a 104-unit viewport (108 dp), 65.4 dp
across: inside the adaptive icon's 66 dp safe circle, so no launcher mask
clips the rim. The background fills the whole 108 dp.
"""
import math, os, sys
N=64; C=32.0
V=104; OFF=20            # viewport units; the dial's grid offset
def hx(s): s=s.lstrip('#'); return [int(s[i:i+2],16) for i in (0,2,4)]
img=[[[0,0,0] for _ in range(N)] for _ in range(N)]
def put(x,y,c,a=1.0):
    if 0<=x<N and 0<=y<N:
        c=hx(c) if isinstance(c,str) else c
        p=img[y][x]; img[y][x]=[round(p[i]*(1-a)+c[i]*a) for i in range(3)]
def mix(a,b,t): a,b=hx(a),hx(b); return [round(a[i]+(b[i]-a[i])*t) for i in range(3)]
def pol(x,y):
    dx,dy=x+.5-C,y+.5-C; return math.hypot(dx,dy), math.degrees(math.atan2(-dy,dx))
def val2ang(v): return 225-27*v          # 0..10 -> degrees, 0 at lower left
def angdiff(a,b): return (a-b+180)%360-180
FONT={'0':["###","#.#","#.#","#.#","###"],'1':[".#.","##.",".#.",".#.","###"],'2':["###","..#","###","#..","###"],
'3':["###","..#",".##","..#","###"],'4':["#.#","#.#","###","..#","..#"],'5':["###","#..","###","..#","###"],
'6':["###","#..","###","#.#","###"],'7':["###","..#",".#.",".#.",".#."],'8':["###","#.#","###","#.#","###"],
'9':["###","#.#","###","..#","###"],'R':["##.","#.#","##.","#.#","#.#"],'P':["##.","#.#","##.","#..","#.."],
'M':["#.#","###","###","#.#","#.#"],'x':["...","#.#",".#.","#.#","..."]}
def text(x,y,s,c):
    for ch in s:
        for j,r in enumerate(FONT[ch]):
            for i,k in enumerate(r):
                if k=='#': put(x+i,y+j,c)
        x+=4
for y in range(N):
    for x in range(N):
        r,a=pol(x,y)
        if r<=31.5 and r>29.6:
            pass
        if 29.5<r<=31.6:   # bezel outer edge dark, chrome by light from top-left
            put(x,y,'#0a0a10')
        if 27.4<r<=30.6:
            t=(math.cos(math.radians(a-135))+1)/2
            ring=(r-27.4)/3.2
            c=mix('#5a6070','#f4f6fc',t)
            if ring<0.25 or ring>0.8: c=mix('#3a3e4a','#b8bcc8',t)
            if abs(ring-0.5)<0.12: c=[min(255,v+30) for v in c]
            put(x,y,c)
        if 26.6<r<=27.4: put(x,y,'#050508')
        if r<=26.6:
            put(x,y,mix('#1c1c28','#08080e',r/26.6))
# red / amber zone band (outer rim)
for y in range(N):
    for x in range(N):
        r,a=pol(x,y)
        if 23.6<r<=26.4:
            for lo,hi,col in ((6.5,7,'#ff9a20'),(7,10,'#e81c1c')):
                A1,A2=val2ang(hi),val2ang(lo)
                if A1<=a<=A2 or A1<=a-360<=A2: put(x,y,col if r>24.6 else mix(col,'#000000',0.4))
# ticks: majors and halves
for k in range(0,21):
    v=k/2; ang=val2ang(v); red=v>=7
    r1,r2,w=(19.4,24.2,1.1) if k%2==0 else (21.6,24.2,0.6)
    c=('#ff5050' if red else '#ffffff') if k%2==0 else ('#ff8080' if red else '#b0b8c8')
    for y in range(N):
        for x in range(N):
            r,a=pol(x,y)
            if r1<r<=r2 and abs(math.radians(angdiff(a,ang)))*r<w: put(x,y,c)
# numerals
for v in range(10):
    ang=math.radians(val2ang(v)); R=15.2
    cx=C+R*math.cos(ang); cy=C-R*math.sin(ang)
    text(round(cx-1.5), round(cy-2.5), str(v), '#ff5050' if v>=7 else '#f4f4f4')
text(27,38,"RPM",'#7880a0')
# gear window with an amber 2
for y in range(45,54):
    for x in range(28,37): put(x,y,'#060606' if 46<=y<=52 and 29<=x<=35 else '#4a4e5a')
for j,r in enumerate(["###","..#","###","#..","###"]):
    for i,k in enumerate(r):
        if k=='#': put(31+i,47+j,'#ffb020')
# needle at 8.3 with shadow
NV=7.5; ang=math.radians(val2ang(NV)); ux,uy=math.cos(ang),-math.sin(ang); px_,py_=-uy,ux
def needle(ox,oy,col,edge,alpha=1.0):
    for y in range(N):
        for x in range(N):
            dx,dy=x+.5-C-ox,y+.5-C-oy
            along=dx*ux+dy*uy; side=dx*px_+dy*py_
            if -6<=along<=23:
                hw=2.3-1.7*(along+6)/29
                if abs(side)<=hw:
                    put(x,y,edge if (side<-hw+0.8 and edge) else col,alpha)
needle(1.2,1.6,'#000000',None,0.6)
needle(0,0,'#ff6a10','#ffc060')
# hub
for y in range(N):
    for x in range(N):
        d=math.hypot(x+.5-C,y+.5-C)
        if d<=4.4:
            t=max(0,min(1,((x+.5-C)*-1+(y+.5-C)*-1)/8+0.5))
            put(x,y,'#0a0a10' if d>3.6 else mix('#3c4050','#e8ecf4',t))
        if d<=1.2: put(x,y,'#20222a')
# glass glare: a faint diagonal sheen
for y in range(N):
    for x in range(N):
        r,_=pol(x,y)
        if r<26.4 and 0<=(x+y)-30<=3 and x<30: put(x,y,'#ffffff',0.07)

def dial():
    """The dial's pixels; None outside its rim."""
    return [[img[y][x] if math.hypot(x+.5-C,y+.5-C)<=31.6 else None for x in range(N)] for y in range(N)]

def carbon():
    """The background: a carbon weave, darker in four steps towards the corners."""
    out=[]
    for y in range(V):
        row=[]
        for x in range(V):
            b=((x//4)+(y//4))%2; s=(x+(y if b else -y))%4
            base=[22,26,36] if b else [16,20,28]
            if s==0: base=[v+8 for v in base]
            d=min(1,math.hypot(x+.5-V/2,y+.5-V/2)/(V*0.7))
            v=1-0.45*round(d*4)/4
            row.append([round(c*v) for c in base])
        out.append(row)
    return out

def vector(px,ox,comment):
    """A vector drawable: one path per colour, a rectangle per run of pixels."""
    runs={}
    for y,row in enumerate(px):
        x=0
        while x<len(row):
            c=row[x]
            if c is None: x+=1; continue
            x0=x
            while x<len(row) and row[x]==c: x+=1
            runs.setdefault('#%02X%02X%02X'%tuple(c),[]).append('M%d,%dh%dv1h-%dz'%(x0+ox,y+ox,x-x0,x-x0))
    out=['<?xml version="1.0" encoding="utf-8"?>','<!-- %s (made by tools/dev/make_icon.py: edit that, not this) -->'%comment,
         '<vector xmlns:android="http://schemas.android.com/apk/res/android"',
         '    android:width="108dp" android:height="108dp" android:viewportWidth="%d" android:viewportHeight="%d">'%(V,V)]
    for col in sorted(runs):
        out.append('    <path android:fillColor="%s" android:pathData="%s" />'%(col,''.join(runs[col])))
    out.append('</vector>')
    return '\n'.join(out)+'\n'

def main():
    root=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..')
    res=os.path.join(root,'android','app','src','main','res','drawable')
    fg,bg=dial(),carbon()
    open(os.path.join(res,'ic_tacho.xml'),'w').write(vector(fg,OFF,'our own icon: a rev counter'))
    open(os.path.join(res,'ic_background.xml'),'w').write(vector(bg,0,'the icon background: a carbon weave'))
    if '--preview' in sys.argv:
        pic=[r[:] for r in bg]
        for y in range(N):
            for x in range(N):
                if fg[y][x] is not None: pic[y+OFF][x+OFF]=fg[y][x]
        with open(sys.argv[sys.argv.index('--preview')+1],'wb') as f:
            f.write(b'P6 %d %d 255\n'%(V,V)); f.write(bytes(v for row in pic for p in row for v in p))

if __name__=='__main__':
    main()
