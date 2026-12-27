import numpy as np, cv2
from PIL import Image
L='/tmp/layers/'
ld=lambda f: np.array(Image.open(L+f).convert('RGBA')).astype(np.float32)/255
orig=np.array(Image.open('/mnt/user-data/uploads/ece30f0d-image.png').convert('RGB')).astype(np.float32)/255
H,W=540,960; yy,xx=np.mgrid[0:H,0:W]
objs=np.zeros((H,W),np.float32)
for fn in ('04_moon.png','05_planet.png','09_figure.png','11_logo.png','13_subtitle.png'):
    objs=np.maximum(objs,ld(fn)[...,3])
man=np.zeros((H,W),np.uint8)
cv2.ellipse(man,(733,186),(60,74),0,0,360,1,-1)              # the "3" badge (the pack's logo mask misses its top)
cv2.ellipse(man,(866,64),(112,38),-17,0,360,1,-1)            # the planet's ring
cv2.circle(man,(869,61),50,1,-1)                             # the planet
cv2.ellipse(man,(851,322),(80,64),0,0,360,1,-1)            # the figure
objm=cv2.dilate(((objs>0.005)|(man>0)).astype(np.uint8),np.ones((13,13),np.uint8))
out=(1-objm).astype(np.float32)
num=cv2.GaussianBlur(orig*out[...,None],(0,0),18); den=cv2.GaussianBlur(out,(0,0),18)[...,None]
fill=num/np.maximum(den,1e-4)                              # under the objects: the sky around them, smoothly
sky=orig*out[...,None]+fill*(1-out[...,None])
# small stars: bright isolated dots
lum=cv2.cvtColor((orig*255).astype(np.uint8),cv2.COLOR_RGB2GRAY).astype(np.float32)
dots=((lum-cv2.GaussianBlur(lum,(0,0),3))>40)&(yy<300)&(objm==0)
bstar=ld('03_bright_stars.png')[...,3]>0.02
dots=dots|(bstar&(objm==0))
dotm=cv2.dilate(dots.astype(np.uint8),np.ones((3,3),np.uint8))
smooth=cv2.inpaint((sky*255).astype(np.uint8),dotm,3,cv2.INPAINT_TELEA).astype(np.float32)/255  # sky with no small stars
# the dark sky under the nebula: a heavy minimum filter of the starless sky, blurred
dark=cv2.erode(smooth,np.ones((41,41),np.uint8)); dark=cv2.GaussianBlur(dark,(0,0),25)
# nebula = what the starless sky has above that dark: alpha from how much brighter/greener it is
diff=np.clip(smooth-dark,0,1)
a=np.clip(diff.max(axis=2)/0.30,0,1)
a=cv2.GaussianBlur(a,(0,0),1.0)
skyw=np.clip((300-yy)/25,0,1).astype(np.float32)
a=a*skyw*(1-cv2.GaussianBlur(objm.astype(np.float32),(0,0),4))   # (no cloud of its own behind the objects)
col=np.where(a[...,None]>0.02,(smooth-dark*(1-a[...,None]))/np.maximum(a[...,None],0.02),0)
col=np.clip(col,0,1)
neb=np.dstack([col,a])
# base: the original below the horizon; above it the dark sky + stars + objects (the nebula drawn separately)
stars_only=np.clip(sky-smooth,0,1)                    # the small stars (as light over the sky)
base=orig.copy()
skyonly=dark                                       # (the small stars go over the clouds, as their own layer)
base=base*(1-skyw[...,None])+skyonly*skyw[...,None]
# objects back over: original pixels where the (soft) object mask is
halo=cv2.dilate(objm,cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(25,25)))
objsoft=np.maximum(cv2.GaussianBlur(halo.astype(np.float32),(0,0),6)*1.15,objm.astype(np.float32)).clip(0,1)   # the objects, with a soft halo of their own sky that stays still
objects=np.dstack([orig,objsoft*skyw])
np.save('stars.npy',stars_only*skyw[...,None]); np.save('neb.npy',neb); np.save('base.npy',base); np.save('objects.npy',objects); np.save('dots.npy',np.argwhere(dots)); np.save('dark.npy',dark); np.save('objsoft.npy',objsoft)
# check: base + nebula + objects == original?
comp=base*(1-neb[...,3:])+neb[...,:3]*neb[...,3:]+stars_only*skyw[...,None]
comp=comp*(1-objects[...,3:])+objects[...,:3]*objects[...,3:]
err=np.abs(comp-orig)[:300]; print('recomposite error above horizon: mean %.4f  95th %.4f'%(err.mean(),np.percentile(err,95)))
Image.fromarray((np.clip(comp,0,1)*255).astype(np.uint8)).save('recomp.png')
v=Image.new('RGB',(960,600)); v.paste(Image.fromarray((neb[:300,:,:3]*neb[:300,:,3:]*255).astype(np.uint8)),(0,0)); v.paste(Image.fromarray((np.clip(base[:300],0,1)*255).astype(np.uint8)),(0,300)); v.save('split.png')
