# v0.29 the owner's photo pack (22 Dec 2026) made ready for the menus -> GameData/UI/ph29 (untracked: the pack is not for the public repo).
# Backgrounds cut to 16:9; real marks in them are blurred away; the menu kit cut off its magenta and saved with its glow.
import numpy as np, os, json
from PIL import Image, ImageFilter, ImageDraw
from scipy import ndimage as N
R='D:/PIXFootball/PESS-Football/'; S=R+'ArtSource/Packs/OWNER_1222/Coupe 98/02_Source_Images/photoreal_sources/sheets/'; O=R+'GameData/UI/ph29/'
def bg(src,out,y=0.5,blur=0,dark=1.0,patch=()):
    im=Image.open(S+src+'.png').convert('RGB')
    for b,r in patch:
        m=Image.new('L',im.size,0); ImageDraw.Draw(m).ellipse(b,fill=255); m=m.filter(ImageFilter.GaussianBlur(r)); im=Image.composite(im.filter(ImageFilter.GaussianBlur(r)),im,m)
    w,h=im.size; ch=int(w*9/16)
    if ch<h: t=int((h-ch)*y); im=im.crop((0,t,w,t+ch))
    if blur: im=im.filter(ImageFilter.GaussianBlur(blur))
    if dark!=1: im=im.point(lambda v:int(v*dark))
    im=im.resize((2240,1260),Image.LANCZOS); im.save(O+out+'.jpg',quality=90)
bg('title_screen','title',0.72); bg('main_menu_bg','menu',0.6); bg('team_select_bg','tunnel',0.35); bg('stadium_intro_bg','aerial',0.75); bg('paris_map_bg','map',0.5)
bg('card_shop_bg','shop',0.45,patch=[((600,60,1100,660),26)]); bg('victory_bg','victory',0.25,blur=16,dark=0.72)
for a,b in [('crowd_night_lights','night'),('crowd_cheer_mixed','cheer'),('crowd_mexican_wave','wave'),('crowd_rain','rain'),('crowd_despair','despair'),('crowd_ultras_tifo','tifo'),('crowd_half_empty','empty'),('crowd_samba_brazil','samba')]: bg(a,b)
for a,b in [('stade_de_france','saint-denis'),('velodrome_marseille','marseille'),('parc_des_princes','paris'),('gerland_lyon','lyon'),('bollaert_lens','lens'),('beaujoire_nantes','nantes'),('lescure_bordeaux','bordeaux'),('toulouse_stadium','toulouse'),('mosson_montpellier','montpellier'),('geoffroy_guichard','saint-etienne')]: bg('tactical_view_'+a,'v_'+b)
def key(src):
    a=np.asarray(Image.open(S+src+'.png').convert('RGB')).astype(np.float32)/255
    m=np.clip(np.minimum(a[...,0],a[...,2])-a[...,1],0,1); al=np.clip(1-m*1.06,0,1); al[al<0.03]=0
    c=np.clip((a-(1-al)[...,None]*np.array([1,0,1.]))/np.maximum(al,0.02)[...,None],0,1); return c,al
def boxes(al,mn=4000):
    l,n=N.label(N.binary_dilation(al>0.25,iterations=3)); return sorted([(s[0].start,s[1].start,s[0].stop,s[1].stop) for s in N.find_objects(l) if (s[0].stop-s[0].start)*(s[1].stop-s[1].start)>mn],key=lambda b:(b[0]//200,b[1]))
def cut(c,al,b,out,pad=0,mul=(1,1,1),a=1.0,inner=None):
    y0,x0,y1,x1=b[0]-pad,b[1]-pad,b[2]+pad,b[3]+pad; q=np.dstack([c[y0:y1,x0:x1]*np.array(mul),al[y0:y1,x0:x1]*a])
    if inner: # the field inside the frame let through a little, so the photo lives behind it
        m=inner; q[m:-m,m:-m,:3]*=np.array([.36,.42,.52]); q[m:-m,m:-m,3]*=0.90
    Image.fromarray((np.clip(q,0,1)*255).astype(np.uint8)).save(O+out+'.png'); print(out,q.shape)
c,al=key('ui_panels'); B=boxes(al); print(len(B),B)
if __name__=='__main__':
    P={i:b for i,b in enumerate(B)}
    json.dump(B,open(R+'Saved/r6/panels.json','w'))
    c2,a2=key('ui_buttons_1'); B2=boxes(a2); print(len(B2),B2[:8])
    pick=lambda cx,cy,BB:min(BB,key=lambda b:abs((b[1]+b[3])/2-cx)+abs((b[0]+b[2])/2-cy))
    k=2336/620; at=lambda x,y,BB:pick(x*k,y*k,BB)
    cut(c,al,at(77,78,B),'hero',inner=64); cut(c,al,at(232,232,B),'win',inner=46); cut(c,al,at(542,232,B),'tab'); cut(c,al,at(387,387,B),'gold'); cut(c,al,at(387,80,B),'ribbon')
    cut(c2,a2,at(382,65,B2),'btn',mul=(.62,.66,.86)); cut(c2,a2,at(237,65,B2),'btn_sel',pad=6,mul=(.80,.80,.92)); cut(c2,a2,at(528,65,B2),'btn_dis',mul=(.55,.6,.7),a=.8)
    cut(c2,a2,at(237,149,B2),'btn_gold',pad=6)
    yy,xx=np.mgrid[0:128,0:128]; r=np.hypot(yy-63.5,xx-63.5)/63.5; g=np.clip(1-r,0,1)**2; Image.fromarray((np.dstack([g,g,g,np.ones((128,128))])*255).astype(np.uint8)).save(O+'glow.png')
    rng=np.random.default_rng(3); s=sum(N.zoom(rng.random((n+1,n+1)),256/(n+1),order=3)[:256,:256]*w for n,w in((4,.5),(9,.3),(20,.2))); s=(s-s.min())/np.ptp(s); yy,xx=np.mgrid[0:256,0:256]; r=np.hypot(yy-127.5,xx-127.5)/127.5
    Image.fromarray((np.dstack([np.ones((256,256,3)),np.clip(s*1.5-.35,0,1)*np.clip(1-r,0,1)**1.2])*255).astype(np.uint8)).save(O+'smoke.png')

# v0.31: two of the crowds above were made from pictures with a real maker's stripes on jackets: our own versions in plain clothes go over them
import os as _os
from PIL import Image as _Im
for _n in ('samba','despair'):
    _f=f'ArtSource/own31/{_n}.png'
    if _os.path.exists(_f): _Im.open(_f).convert('RGB').resize((2240,1260),_Im.LANCZOS).save(f'GameData/UI/ph29/{_n}.jpg',quality=88)
