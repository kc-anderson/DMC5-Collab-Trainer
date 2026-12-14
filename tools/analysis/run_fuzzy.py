import json,sys
sys.path.insert(0,'.')
from fuzzy import fuzzy, load_img
img=load_img()
b=json.load(open('broken_v123c.json'))
out=[]
for r in b:
    if any(c[2]==1 for c in r['cand']): continue
    raw,ins,masks,res=fuzzy(r['pat'],img)
    r['fuzzy']=[(n,mp,[hex(h) for h in hits] if hits is not None else None) for n,mp,hits in res]
    out.append(r)
    best=next(((n,h) for n,mp,h in res if h is not None and len(h)==1),None)
    print('%-5s %-45s %-28s %s' % (r['status'],r['file'].split('/')[-1],r['var'][:28], ' '.join('%s:%s'%(n,len(h) if h is not None else '-') for n,mp,h in res)))
json.dump(out,open('fuzzy_results.json','w'),indent=1)
