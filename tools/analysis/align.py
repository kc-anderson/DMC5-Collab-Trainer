import pickle,collections,bisect
t6=pickle.load(open('tu6_table.pkl','rb')); t8=pickle.load(open('tu8_table.pkl','rb'))
def toks(t):
    return [ (t['feat'].get(a,(None,0))[0] if a>0 else None) for a in t['seq']]
s6,s8=toks(t6),toks(t8)
c6=collections.Counter(x for x in s6 if x); c8=collections.Counter(x for x in s8 if x)
u8={x:i for i,x in enumerate(s8) if x and c8[x]==1}
anch=[(i,u8[x]) for i,x in enumerate(s6) if x and c6[x]==1 and x in u8]
print('unique anchors',len(anch))
# LIS on second coordinate
import numpy as np
P=[b for a,b in anch]; tails=[];tidx=[];prev=[-1]*len(P)
for k,v in enumerate(P):
    j=bisect.bisect_left(tails,v)
    if j==len(tails): tails.append(v); tidx.append(k)
    else: tails[j]=v; tidx[j]=k
    prev[k]=tidx[j-1] if j>0 else -1
k=tidx[-1]; lis=[]
while k>=0: lis.append(anch[k]); k=prev[k]
lis.reverse(); print('LIS anchors',len(lis))
pairs=dict(lis)
# fill equal-length gaps
filled=0
full=[(-1,-1)]+lis+[(len(s6),len(s8))]
for (a0,b0),(a1,b1) in zip(full,full[1:]):
    if a1-a0==b1-b0:
        for d in range(1,a1-a0):
            pairs[a0+d]=b0+d; filled+=1
print('gap-filled',filled,'total aligned entries',len(pairs),'of',len(s6))
# function map tu6 addr -> tu8 addr with vote
votes=collections.defaultdict(collections.Counter)
for i,j in pairs.items():
    a,b=t6['seq'][i],t8['seq'][j]
    if a>0 and b>0: votes[a][b]+=1
fmap={}
amb=0
for a,c in votes.items():
    (b,n),=c.most_common(1)
    if n==sum(c.values()): fmap[a]=b
    else: amb+=1
print('fn map',len(fmap),'ambiguous',amb)
same=sum(1 for a,b in fmap.items() if t6['feat'].get(a,(0,))[0]==t8['feat'].get(b,(1,))[0])
print('identical-feature pairs',same)
pickle.dump(fmap,open('fmap_table.pkl','wb'))
