import json,re,numpy as np,collections,sys
img=open(sys.argv[1],'rb').read()
meth=json.load(open('tu8_methods.json'))
idmap={}
for rva,t,n in meth:
    m=re.search(r'(\d+)$',n)
    if m: idmap[int(m.group(1))]=rva
print('ids',len(idmap),min(idmap),max(idmap))
# address -> count (to pick distinctive)
cnt=collections.Counter(idmap.values())
sample=[(i,a) for i,a in idmap.items() if cnt[a]==1][:2000:20]
for align in range(0,8,8):
    q=np.frombuffer(img[align:len(img)-(len(img)-align)%8],dtype='<u8')
    deltas=collections.Counter()
    for i,a in sample:
        hits=np.nonzero(q==(0x140000000+a))[0]
        for h in hits[:20]:
            deltas[(align+h*8)-i*8]+=1
            for stride in (16,24,32):
                deltas[('s%d'%stride,(align+h*8)-i*stride)]+=1
    print(deltas.most_common(5))
