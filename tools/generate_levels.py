# SPDX-License-Identifier: GPL-3.0-or-later
"""Original procedural formations; no imported level input. Python 3."""
import random
from pathlib import Path
R=random.Random(921201)
levels=[]
def normalize(p):
    a=min(x for x,y,z in p); b=min(y for x,y,z in p)
    return tuple(sorted((x-a,y-b,z) for x,y,z in p))
# Traditional turtle: 84 body tiles, three protrusions, 36+16+4+1.
p={(2*x+4,2*y,0) for y,w in enumerate([12,8,10,12,12,10,8,12]) for x in range((12-w)//2,(12+w)//2)}
p.update([(2,7,0),(28,7,0),(30,7,0)])
for z,w in [(1,6),(2,4),(3,2)]:
    p.update((16-w+2*x,8-w+2*y,z) for x in range(w) for y in range(w))
p.add((15,7,4)); assert len(p)==144
levels.append(normalize(p))
# Symmetric row silhouettes with supported upper terraces; each row is
# constructed on a full-tile grid. Distinct normalized geometry required.
for difficulty,count in [(0,70),(1,70),(2,60)]:
    for k in range(count):
        while True:
            h=R.randint(5+difficulty,7+difficulty); w=R.randint(8+difficulty,11+difficulty)
            family=k%7
            base=set()
            for y in range(h):
                d=abs(2*y-h+1)/(h-1)
                if family==0: trim=round(d*2)
                elif family==1: trim=round((1-d)*2)
                elif family==2: trim=2 if y in (0,h-1) else 0
                elif family==3: trim=1 if y%2 else 0
                elif family==4: trim=round(d*3)
                elif family==5: trim=R.randint(0,2)
                else: trim=round((1-d)*3)
                for x in range(trim,w-trim):
                    if family in (1,6) and 0<y<h-1 and abs(2*x-w+1)<=1: continue
                    base.add((x,y))
            p={(2*x,2*y,0) for x,y in base}; prev=base
            for z in range(1,2+difficulty):
                eligible={(x,y) for x,y in prev if (x-1,y) in prev and (x+1,y) in prev and (x,y-1) in prev and (x,y+1) in prev}
                if not eligible: break
                if difficulty==0: eligible={ (x,y) for x,y in eligible if (x+y+k)%3!=0 }
                prev=eligible; p.update((2*x,2*y,z) for x,y in prev)
            if len(p)%2:
                top=max(z for x,y,z in p); p.remove(min(t for t in p if t[2]==top))
            # Vary symmetric edge notches without disturbing upper supports.
            for y in range(h):
                if R.random()<0.35:
                    row=sorted(t for t in p if t[1]==2*y and t[2]==0)
                    if len(row)>4:
                        for t in (row[0],row[-1]):
                            if (t[0],t[1],1) not in p: p.remove(t)
            if len(p)%2: p.remove(min(t for t in p if t[2]==max(u[2] for u in p)))
            q=normalize(p)
            if 40<=len(q)<=200 and q not in levels: break
        levels.append(q)
assert len(levels)==201
out=Path(__file__).resolve().parents[1]/'src/levels.h'
with out.open('w') as f:
    f.write('/* Original level geometry: CC BY-SA 4.0, where rights exist. */\n#ifndef ORIGINAL_LEVELS_H\n#define ORIGINAL_LEVELS_H\n')
    f.write('static const unsigned char original_count[201]={'+','.join(str(len(p)) for p in levels)+'};\n')
    f.write('static const unsigned char original_xyz[201][200][3]={\n')
    for p in levels: f.write('{'+','.join('{%d,%d,%d}'%t for t in p)+'},\n')
    f.write('};\n#endif\n')
for a,b in [(0,71),(71,141),(141,201)]: print(a+1,b,min(map(len,levels[a:b])),max(map(len,levels[a:b])))
