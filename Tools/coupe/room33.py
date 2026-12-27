"""v0.33 room33, the trophy room: room33_render.py turns the 3D pieces in Blender, then: room33.py <renders dir> <out dir>: each piece as pixel art: <id>.png 6 x 4 pictures of 144, <id>_s.png one of 54"""
import sys,os,glob; import numpy as np; from PIL import Image
def small(im,n):
    a=np.asarray(im.convert('RGBA'),np.float32)/255; k=a.shape[0]//n if a.shape[0]%n==0 else 0
    if k: al=a[...,3:].reshape(n,k,n,k,1).mean((1,3)); c=(a[...,:3]*a[...,3:]).reshape(n,k,n,k,3).mean((1,3))/np.maximum(al,1e-4)
    else: b=np.asarray(im.convert('RGBa').resize((n,n),Image.LANCZOS),np.float32)/255; al=b[...,3:]; c=b[...,:3]/np.maximum(al,1e-4)
    on=al[...,0]>.5; l=(c@[.299,.587,.114])[...,None]; c=np.clip((l+(c-l)*1.22-.5)*1.1+.5,0,1); q=np.pad(on,1); e=on&~(q[:-2,1:-1]&q[2:,1:-1]&q[1:-1,:-2]&q[1:-1,2:]); c[e]*=.38; return c,on
G={}
def lift(im,d):   # every piece as bright as its neighbours: its light parts to .9, its middle to .45 at least
    a=np.asarray(im.convert('RGBA'),np.float32)/255; on=a[...,3]>.5
    if d not in G: l=(a[...,:3]@[.299,.587,.114])[on]; h=np.percentile(l,97); k=min(1.35,max(1.,.9/max(h,.05))); m=min(.9,np.median(l)*k); G[d]=(k,min(1.,max(.82,np.log(.45)/np.log(max(m,.02)))) if m<.45 else 1.)
    n=os.path.basename(d); k,g=G[d]
    if n=='g_saint-denis': k,g=1.12,1.
    c=np.clip(a[...,:3]*k,0,1); l=np.maximum(c.max(-1,keepdims=True),1e-3); c=c/l*l**g
    if n=='cup': w=(c[...,:1]>c[...,2:]*1.5); c=np.where(w,np.clip(c*[1.04,1.2,1.05],0,1),c)
    a[...,:3]=c; a=np.clip(a,0,1); return Image.fromarray((a*255).astype(np.uint8))
def main(s,o):
    os.makedirs(o,exist_ok=True)
    for d in sorted(glob.glob(s+'/*/23.png')):
        d=os.path.dirname(d); n=os.path.basename(d); src=[lift(Image.open('%s/%02d.png'%(d,i)),d) for i in range(24)]; fr=[small(i,144) for i in src]; S=np.zeros((576,864,3),np.uint8); A=np.zeros((576,864),bool)
        for i,(c,on) in enumerate(fr): y,x=i//6*144,i%6*144; S[y:y+144,x:x+144]=(c*255).astype(np.uint8)*on[...,None]; A[y:y+144,x:x+144]=on
        pal=Image.fromarray(S[A].reshape(-1,1,3)).quantize(56,method=Image.Quantize.MEDIANCUT); im=Image.fromarray(S).quantize(palette=pal,dither=Image.Dither.NONE).convert('RGBA'); im.putalpha(Image.fromarray((A*255).astype(np.uint8))); im.save(f'{o}/{n}.png',optimize=True)
        c,on=small(src[2],54); t=Image.fromarray((c*255).astype(np.uint8)).quantize(palette=pal,dither=Image.Dither.NONE).convert('RGBA'); t.putalpha(Image.fromarray((on*255).astype(np.uint8))); t.save(f'{o}/{n}_s.png',optimize=True); print(n)
main(*sys.argv[1:3])
