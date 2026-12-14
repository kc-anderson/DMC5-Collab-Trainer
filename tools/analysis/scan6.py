import sys,json; sys.path.insert(0,'.')
from pe import scan
img6=open('tu6.img','rb').read()
rows=json.load(open('pats_v123c.json'))
res={}
for r in rows:
    p=r['pat']
    if p not in res: res[p]=scan(img6,p,limit=3)
json.dump({p:v for p,v in res.items()},open('tu6_pathits.json','w'))
import collections
print(collections.Counter(len(v) for v in res.values()))
# compare with AOBList.ini
aob={}
for l in open('/dev/stdin'):
    if '=' in l:
        k,v=l.rstrip('\r\n').rsplit('=',1)
        try: aob[k.strip()]=int(v,16)
        except: pass
agree=sum(1 for k,v in aob.items() if k in res and res[k] and res[k][0]==v)
print('AOBList entries',len(aob),'agree with TU6 first match',agree)
