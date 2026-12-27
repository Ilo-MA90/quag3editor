# A level as the Switch shows it (16:9: the level in the middle, its background continued at the sides), with the
# proposed background motion: a faint layer of mist that drifts and waves, and the background breathing in brightness.
# Only the background moves; floors, ladders, domes, Sammy and the status bar are drawn over it, still.
import numpy as np, cv2, re, subprocess, sys, io
from PIL import Image, ImageDraw, ImageFont
src=open('/home/claude/q3/src/sammy_art.inc').read()
def sheet(name):
    m=re.search(r'\{"%s", (\d+), (\d+), kArt_'%name,src); w,h=int(m.group(1)),int(m.group(2))
    m=re.search(r'kArt_%s\[\d+\] = \{(.*?)\};'%name,src,re.S); d=[int(x) for x in re.findall(r'\d+',m.group(1))]
    px=bytearray()
    for k in range(0,len(d)-4,5): px+=bytes(d[k+1:k+5])*d[k]
    return np.array(Image.frombytes('RGBA',(w,h),bytes(px[:w*h*4]))).astype(np.float32)/255
SAMMY={(255,255,0):(212,190,128),(255,204,0):(170,140,78),(255,102,0):(118,72,44),(102,153,255):(214,218,224),(102,102,255):(150,156,166),(0,238,0):(196,44,34),(0,119,0):(110,24,20),(0,187,0):(160,36,28)}
def recol(a,box=None):
    a=a.copy(); x0,y0,x1,y1=box or (0,0,a.shape[1],a.shape[0])
    for (r,g,b),(R,G,B) in SAMMY.items():
        m=(np.abs(a[y0:y1,x0:x1,0]*255-r)<1)&(np.abs(a[y0:y1,x0:x1,1]*255-g)<1)&(np.abs(a[y0:y1,x0:x1,2]*255-b)<1)&(a[y0:y1,x0:x1,3]>0)
        a[y0:y1,x0:x1,:3][m]=np.array([R,G,B])/255
    return a
robot=recol(sheet('robot')); misc=sheet('misc'); misc=recol(misc,(4,0,29,32))
for y in range(4):
    for x in range(4):
        p=misc[y,x]
        if p[3]>0:
            if abs(p[0]*255-0x33)<1: misc[y,x,:3]=184/255
            elif abs(p[0]*255-0)<1: misc[y,x,:3]=92/255
hud=sheet('hud')
def load_level(n):
    L=open('/home/claude/q3/campaign/%s.q3l'%n).read().splitlines(); lv={'floors':[],'ladders':[],'pads':[],'tiles':1}
    for l in L:
        w=l.split()
        if not w: continue
        if w[0]=='name': lv['name']=l[5:]
        elif w[0]=='background': lv['bg']=int(w[1])
        elif w[0]=='tiles': lv['tiles']=int(w[1])
        elif w[0]=='start': lv['start']=(float(w[1]),float(w[2]))
        elif w[0]=='exit': lv['exit']=(float(w[1]),float(w[2]))
        elif w[0]=='floor': lv['floors'].append([tuple(map(float,p.split(','))) for p in w[1:] if ',' in p])
        elif w[0]=='ladder': lv['ladders'].append((float(w[1]),float(w[2]),float(w[3])))
        elif w[0]=='pad': lv['pads'].append((float(w[2]),float(w[3])))
    return lv
def bgtile(n):
    return np.array(Image.open(io.BytesIO(subprocess.run(['/tmp/bgx',str(n)],capture_output=True).stdout)).convert('RGB')).astype(np.float32)/255
CW,LW,H,SX=854,640,480,107
def comp(dst,img,x,y,a=1.0):
    h,w=img.shape[:2]; x,y=int(round(x)),int(round(y))
    X0,Y0,X1,Y1=max(0,x),max(0,y),min(dst.shape[1],x+w),min(dst.shape[0],y+h)
    if X1<=X0 or Y1<=Y0: return
    s=img[Y0-y:Y1-y,X0-x:X1-x]; al=s[...,3:4]*a; d=dst[Y0:Y1,X0:X1]
    if d.shape[2]==4: d[...,:3]=s[...,:3]*al+d[...,:3]*(1-al); d[...,3:]=al+d[...,3:]*(1-al)
    else: d[:]=s[...,:3]*al+d*(1-al)
def floor_y(f,x):
    for (x1,y1),(x2,y2) in zip(f,f[1:]):
        if min(x1,x2)<=x<=max(x1,x2) and x1!=x2: return y1+(x-x1)*(y2-y1)/(x2-x1)
    return None
def scenery(lv):
    """everything in front of the background, as one RGBA picture of the level (640 x 480)"""
    fg=np.zeros((H,LW,4),np.float32); tl=sheet('tiles%d'%lv['tiles'])
    for f in lv['floors']:
        l=int(round(min(p[0] for p in f))); r=int(round(max(p[0] for p in f))); W=r-l; sx0=29
        for c in range(W):
            x=l+c; y=floor_y(f,x+0.5)
            if y is None: continue
            if c>=W-29: sx,sy=sx0+(c-(W-29)),8
            elif c<29: sx,sy=sx0+c,0
            else: sx,sy=sx0+(c-29)%29,16
            comp(fg,tl[sy:sy+8,sx:sx+1],x,np.floor(y))
    for (x,t,b) in lv['ladders']:
        x,t,b=int(round(x)),int(round(t)),int(round(b))
        for y in range(t,b):
            k=((y-b)%4+4)%4
            if k==3: fg[y,x:x+18]=(0,0,0,1)
            else: c={0:0x44,1:0x77,2:0xaa}[k]/255; fg[y,x+4:x+14]=(c,c,c,1)
        for xx,v in ((1,0),(2,1),(3,0),(14,0),(15,1),(16,0)): fg[t:b,x+xx]=(v,v,v,1)
    def fl_under(p):
        best=None
        for f in lv['floors']:
            y=floor_y(f,p[0])
            if y is not None and y>=p[1]-6 and (best is None or y<best): best=y
        return best if best is not None else p[1]
    def dome(p,sx,sy):
        fy=round(fl_under(p)); l=round(p[0]-13.5); comp(fg,misc[sy:sy+18,sx:sx+27],l,fy-70)
    dome(lv['start'],30,0)
    if 'exit' in lv: dome(lv['exit'],0,46)
    for p in lv['pads']: dome(p,0,46)
    st=robot[49:93,187:204]; fy=fl_under(lv['start']); comp(fg,st,lv['start'][0]-8,fy-44)
    # status bar
    hb=hud.copy(); comp(fg,hb,0,396)
    fg[409:424,75:140]=(1,0,0,1); fg[409:424,153:219]=(0,0,0,1)
    for i in range(3): comp(fg,misc[0:32,4:29],240+30*i,406)
    for i in range(10): comp(fg,misc[0:4,0:4],379+12*(i%5),414+10*(i//5))
    return fg
def levelbox(canvas,lv,n):
    im=Image.fromarray((np.clip(canvas,0,1)*255).astype(np.uint8)); d=ImageDraw.Draw(im)
    f=ImageFont.truetype('/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf',12)
    txt='Level %d  %s'%(n,lv['name']); w=f.getlength(txt); right=int(np.ceil(w))+13; ox,oy=10,6
    d.rectangle([ox+3,oy+3,ox+right,oy+21],outline=(221,8,6)); d.rectangle([ox+4,oy+4,ox+right-1,oy+20],fill=(255,255,255),outline=(0,0,0))
    d.text((ox+9,oy+17),txt,font=f,fill=(0,0,0),anchor='ls')
    return np.array(im).astype(np.float32)/255
# the mist: big soft tileable noise, two layers moving opposite ways, each waving
rng=np.random.default_rng(3)
def tile_noise(w,h,cells,blur):
    n=rng.random((cells[1],cells[0])).astype(np.float32)
    n=np.tile(n,(3,3)); n=cv2.resize(n,(w*3,h*3),interpolation=cv2.INTER_CUBIC); n=cv2.GaussianBlur(n,(0,0),blur)[h:2*h,w:2*w]
    n=(n-n.min())/(n.max()-n.min()); return n
def wisps(c1,c2):
    n=0.65*tile_noise(512,256,c1,22)+0.35*tile_noise(512,256,c2,7)       # big soft shapes, with finer wisps in them
    n=(n-n.min())/(n.max()-n.min()); return np.clip((n-0.45)*2.4,0,1)**1.3
mistA=wisps((8,4),(24,12)); mistB=wisps((6,3),(18,9))
def mist_at(t,strength):
    yy,xx=np.mgrid[0:H,0:CW]
    out=np.zeros((H,CW),np.float32)
    for m,vx,ph,amp,k in ((mistA,11.0,0.0,12.0,1.0),(mistB,-7.0,1.7,15.0,0.8)):
        wave=amp*np.sin(2*np.pi*(yy/140.0)+2*np.pi*t/7.0+ph)          # each row slid a little: the wave
        u=np.floor(xx+vx*t+wave).astype(np.int64)%512; v=np.floor(yy*0.9+2*np.sin(2*np.pi*t/14+ph)).astype(np.int64)%256
        out+=m[v,u]*k
    return np.clip(out,0,1)*strength
def render(n,secs,mist_strength,pulse,path,tag):
    lv=load_level(n); tile=bgtile(lv['bg']); th,tw=tile.shape[:2]
    bg=np.zeros((H,CW,3),np.float32)
    for y in range(0,H,th):
        for x in range(-((SX+tw-1)//tw)*tw,LW+SX,tw):
            X0=SX+x; a=max(0,X0); b=min(CW,X0+tw); hh=min(th,H-y)
            if b>a: bg[y:y+hh,a:b]=tile[:hh,a-X0:b-X0]
    fg=scenery(lv)
    lum=float((0.299*bg[...,0]+0.587*bg[...,1]+0.114*bg[...,2]).mean())
    mist_strength=float(np.clip(0.10+0.62*lum,0.16,0.55)); pulse=float(np.clip(0.04+0.08*lum,0.05,0.10))
    print(n, 'background brightness %.2f -> mist %.2f, pulse %.2f'%(lum,mist_strength,pulse))
    big=np.zeros((H,CW,4),np.float32); big[:,SX:SX+LW]=fg
    ff=subprocess.Popen(['ffmpeg','-y','-loglevel','error','-f','rawvideo','-pix_fmt','rgb24','-s','%dx%d'%(CW*2,H*2),'-r','30','-i','-',
        '-c:v','libx264','-preset','veryfast','-crf','18','-pix_fmt','yuv420p',path],stdin=subprocess.PIPE)
    for t in range(int(secs*30)):
        s=t/30
        ps=np.sin(2*np.pi*s/7); f=np.clip(bg*(1+pulse*ps)+pulse*0.5*ps,0,1)          # brighter and darker, on dark backgrounds too                                    # breathing
        m=mist_at(s,mist_strength)[...,None]; f=f*(1-m)+np.array([1.0,1.0,1.0])*m     # the mist, behind everything else
        f=f*(1-big[...,3:])+big[...,:3]*big[...,3:]
        f=levelbox(f,lv,int(n))
        img=Image.fromarray((np.clip(f,0,1)*255).astype(np.uint8)); d=ImageDraw.Draw(img)
        d.text((CW-8,18),tag,font=ImageFont.truetype('/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf',11),fill=(255,255,255),anchor='rs')
        fr=np.array(img.resize((CW*2,H*2),Image.NEAREST))
        ff.stdin.write(fr.tobytes())
        if t==60: img.save(path.replace('.mp4','.png'))
    ff.stdin.close(); ff.wait()
if __name__=='__main__':
    import sys
    for i,n in enumerate(sys.argv[1:]): render(n,6,0,0,'/tmp/bgm/c%d.mp4'%i,'mock-up: background motion')
