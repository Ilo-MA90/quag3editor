import numpy as np
def encode(rgba):
    h,w,_=rgba.shape; px=rgba.reshape(-1,4).astype(np.uint8)
    out=bytearray(b'qoif'+w.to_bytes(4,'big')+h.to_bytes(4,'big')+bytes([4,0]))
    idx=[(0,0,0,0)]*64; prev=(0,0,0,255); run=0
    tl=[tuple(p) for p in px.tolist()]
    n=len(tl)
    for i,p in enumerate(tl):
        if p==prev:
            run+=1
            if run==62 or i==n-1: out.append(0xC0|(run-1)); run=0
            continue
        if run: out.append(0xC0|(run-1)); run=0
        h_=(p[0]*3+p[1]*5+p[2]*7+p[3]*11)%64
        if idx[h_]==p: out.append(h_)
        else:
            idx[h_]=p
            if p[3]==prev[3]:
                dr=(p[0]-prev[0]+128)%256-128; dg=(p[1]-prev[1]+128)%256-128; db=(p[2]-prev[2]+128)%256-128
                if -2<=dr<=1 and -2<=dg<=1 and -2<=db<=1: out.append(0x40|((dr+2)<<4)|((dg+2)<<2)|(db+2))
                else:
                    dr_dg=dr-dg; db_dg=db-dg
                    if -32<=dg<=31 and -8<=dr_dg<=7 and -8<=db_dg<=7: out+=bytes([0x80|(dg+32),((dr_dg+8)<<4)|(db_dg+8)])
                    else: out+=bytes([0xFE,p[0],p[1],p[2]])
            else: out+=bytes([0xFF,p[0],p[1],p[2],p[3]])
        prev=p
    out+=bytes([0]*7+[1]); return bytes(out)
