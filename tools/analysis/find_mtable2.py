import json,re,numpy as np,collections,sys
img=open(sys.argv[1],'rb').read()
meth=json.load(open('tu8_methods.json'))
idmap={}
for rva,t,n in meth:
    m=re.search(r'(\d+)$',n)
    if m and int(m.group(1))<1000000: idmap[int(m.group(1))]=rva
cnt=collections.Counter(idmap.values())
sample=[(i,a) for i,a in sorted(idmap.items()) if cnt[a]==1][::400]
print(len(sample))
q=np.frombuffer(img[:len(img)//8*8],dtype='<u8')
hitsby={}
for i,a in sample:
    hitsby[i]=[int(h)*8 for h in np.nonzero(q==(0x140000000+a))[0][:50]]
print(collections.Counter(len(v) for v in hitsby.values()))
for stride in range(8,0x60,8):
    d=collections.Counter()
    for i,hs in hitsby.items():
        for h in hs: d[h-i*stride]+=1
    print(stride, d.most_common(2))
single=sorted((hs[0],i) for i,hs in hitsby.items() if len(hs)==1)
for h,i in single[:15]: print(hex(h),i)
print('...')
for h,i in single[-5:]: print(hex(h),i)
import numpy
hs=[h for h,i in single]; print('range',hex(min(hs)),hex(max(hs)))
print('monotonic id order?', sum(1 for a,b in zip(single,single[1:]) if b[1]>a[1]), len(single))
