import json,sys,collections
sys.path.insert(0,'.')
from pe import load_img, scan
img=load_img()
st={}
for l in open('scan_tu8.tsv'):
    s,f,ln,p,c,a=l.rstrip('\n').split('\t'); st[(f,int(ln))]=s
v1=json.load(open('pats_v123c.json')); v4=json.load(open('pats_v124h.json')); v2=json.load(open('pats_v200.json'))
def idx(rows):
    d=collections.defaultdict(list)
    for r in rows: d[(r['file'],r['var'])].append(r)
    return d
i4=idx(v4); i2=idx(v2)
cache={}
def sc(p):
    if p not in cache: cache[p]=scan(img,p,limit=3)
    return cache[p]
out=[]
for r in v1:
    s=st.get((r['file'],r['line']))
    if s=='ok': continue
    cand=[]
    for tag,ix in (('124h',i4),('200',i2)):
        for r2 in ix.get((r['file'],r['var']),[]) if r['var'] else []:
            if r2['pat']!=r['pat']:
                res=sc(r2['pat']); cand.append((tag,r2['pat'],len(res),[hex(x) for x in res]))
    r['status']=s; r['cand']=cand
    out.append(r)
json.dump(out,open('broken_v123c.json','w'),indent=1)
n_fix=sum(1 for r in out if any(c[2]==1 for c in r['cand']))
n_cand=sum(1 for r in out if r['cand'])
print('broken sites',len(out),'with changed pattern in 124h/200',n_cand,'of which unique on TU8',n_fix)
for r in out:
    if r['cand']: print(r['status'],r['file'],r['var'],[(c[0],c[2]) for c in r['cand']])
