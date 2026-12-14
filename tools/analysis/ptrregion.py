import numpy as np,sys,struct
def region(path,textend,seed):
    img=open(path,'rb').read()
    q=np.frombuffer(img[:len(img)//8*8],dtype='<u8')
    isp=(q>=0x140001000)&(q<0x140000000+textend)
    i=seed//8
    # extend while density of pointers in a 64-window stays > 0.9
    lo=i
    while lo>0 and isp[max(0,lo-64):lo].mean()>0.9: lo-=64
    hi=i
    while hi<len(q) and isp[hi:hi+64].mean()>0.9: hi+=64
    return img,q,isp,lo,hi
for path,te,seed in (('tu8.img',0x1000+72430823,0x76999f8),):
    img,q,isp,lo,hi=region(path,te,seed)
    print(path,hex(lo*8),hex(hi*8),(hi-lo),'entries')
np.save('tu8_ptrs.npy',q[lo:hi]); open('tu8_region.txt','w').write('%d %d'%(lo*8,hi*8))
