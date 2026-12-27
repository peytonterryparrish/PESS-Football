"""v0.33 gk33, the keeper of the mouse game, drawn for its cameras (PixelLab, from the owner's own keeper in a plain magenta kit; the game puts the
team's colours in): gk33.py <folder of the drawings> <out dir>: gk33.png (cells of 160, the point under him at 80, 116) and gk33.json (takes, gloves)"""
import sys,json,glob; import numpy as np; from PIL import Image
from collections import deque
D,O=sys.argv[1]+'/',sys.argv[2]+'/'; C=160; PX,PY=80,116
# take: (file, seed, frames, turned upside down, held at the feet (True) or under the body (False))
T={'stand':[('set',12,[0],0,1)],'set':[('set',12,[2,3,4,5,6,7,8],0,1)],'side':[('side',12,[1,2,3,4,5,6,7,8],0,1)],'run':[('run',11,[3,4,5,6,7,8],0,1)],
'up':[('upA',23,[1,2,3,4,5,6],0,1),('downB',22,[1,2,3,4,5,6],1,0)],'down':[('downA',22,[1,2,3,4,5,6],0,1),('downB',22,[1,2,3,4,5,6],0,0)],
'rise':[('downC',22,[3,4,5,6,7,8],0,1)],'chest':[('hug',21,[1,2,3,4,5,6,7,8],0,1)],'over':[('reach',21,[1,2,3,4,5,6,7,8],0,1)],'low':[('kneel',22,[1,2,3,4,5,6,7,8],0,1)],
'throw':[('throw',13,[1,2,3,4,5,6,7,8],0,1)],'punt':[('punt',12,[1,2,3,4,5,6,7,8],0,1)]}
FLY={('up',4):.35,('up',5):.7,('up',6):1.,('down',3):.35,('down',4):.7,('down',5):1.,('down',6):1.}   # how far the held point has gone from his feet to under his body
def main_part(a):   # the man alone: no ball, line or shadow lying beside him
    on=a[...,3]>99; H,W=on.shape; lab=np.zeros((H,W),int); n=0; best=(0,0)
    for y,x in zip(*np.nonzero(on)):
        if lab[y,x]: continue
        n+=1; q=deque([(y,x)]); lab[y,x]=n; s=0
        while q:
            v,u=q.popleft(); s+=1
            for dv in(-1,0,1):
                for du in(-1,0,1):
                    p,r=v+dv,u+du
                    if 0<=p<H and 0<=r<W and on[p,r] and not lab[p,r]: lab[p,r]=n; q.append((p,r))
        best=max(best,(s,n))
    a=a.copy(); keep=lab==best[1]
    for i in range(1,n+1):
        if i!=best[1]:
            ys,xs=np.nonzero(lab==i); g=a[ys,xs,:3].astype(int); ky,kx=np.nonzero(keep)
            if len(ys)<60 and g.min()>-1 and g.mean()>150 and np.ptp(g,axis=1).mean()<30 and min(abs(ys.mean()-ky).min(),99)<3 and np.hypot(ky-ys.mean(),kx-xs.mean()).min()<7: keep|=lab==i   # a glove a pixel apart
    a[~keep]=0; a[...,3]=np.where(keep,255,0); return a
rows=[]; J={'cell':C,'pivot':[PX,PY],'takes':{}}
for k,L in T.items():
    fr=[]; ha=[]; n=0
    for f,s,ix,flip,feet in L:
        for i in ix:
            n+=1; m=Image.open(D+f'a_{f}_{s}_{i:02d}.png').convert('RGBA'); m=m.transpose(Image.FLIP_TOP_BOTTOM) if flip else m; a=main_part(np.asarray(m)); ys,xs=np.nonzero(a[...,3]); 
            mg=(a[...,0].astype(int)-a[...,1]>25)&(a[...,2].astype(int)-a[...,1]>12)&(a[...,3]>0); dk=(a[...,:3].max(-1)<70)&(a[...,3]>0)
            low=ys>ys.max()-8; fx,fy=(xs[low].mean(),ys.max()+1) if k not in('up','down') or n<4 else (xs.mean(),ys.mean())
            t=0. if feet and (k,n) not in FLY else FLY.get((k,n),1. if not feet else 0.); cx,cy=xs.mean(),ys.mean()+6
            if k in('up','down'):
                f0=(xs[ys>ys.max()-8].mean(),ys.max()+1) if k=='up' or n<=2 else (xs.mean(),ys.mean()+22); fx,fy=f0[0]*(1-t)+cx*t,f0[1]*(1-t)+cy*t
            gl=(a[...,:3].min(-1)>150)&(a[...,3]>0); gy,gx=np.nonzero(gl); tgt=(gx.mean(),gy.mean()) if len(gy) else (cx+10,cy-16)
            if k in('chest','low') and n>5: tgt=(fx+9,fy-47)
            if k=='up' and n>4: tgt=(gx.mean(),gy.min()+3) if len(gy) else (cx,ys.min()+3)
            if k=='down' and n>4: tgt=(gx.mean(),gy.max()-3) if len(gy) else (cx,ys.max()-3)
            cell=Image.new('RGBA',(C,C))
            if k=='throw': b=(a[...,2].astype(int)>a[...,0].astype(int)+12)&(a[...,1].astype(int)>a[...,0].astype(int)-20)&(a[...,3]>0); a[b]=(228,228,232,255)   # a ball it drew: his glove
            src=Image.fromarray(a); dx,dy=PX-int(round(fx)),PY-int(round(fy)); cell.paste(src,(dx,dy)); fr.append(cell); ha.append([round(float(tgt[0]+dx-PX),1),round(float(tgt[1]+dy-PY),1)])
            q=np.asarray(cell)[...,3]>0; assert q.sum()>=0.98*(a[...,3]>0).sum(),(k,n,'cut',q.sum(),(a[...,3]>0).sum())
    J['takes'][k]={'row':len(rows),'n':len(fr),'hands':ha}; rows.append(fr)
W=max(map(len,rows)); S=Image.new('RGBA',(W*C,len(rows)*C)); [S.paste(c,(x*C,y*C)) for y,r in enumerate(rows) for x,c in enumerate(r)]
S.save(O+'gk33.png'); json.dump(J,open(O+'gk33.json','w')); print(S.size,{k:v['n'] for k,v in J['takes'].items()})
