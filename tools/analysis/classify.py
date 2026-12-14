import json,sys,collections
sys.path.insert(0,'.')
from addrmap import map_addr, window_compare, fn6
from pe import build_pattern
rows=json.load(open('sites.json'))
res=collections.Counter()
for r in rows:
    a6=r['a6']
    if a6 is None:
        r['cls']='no-unique-TU6-hit'; res[r['cls']]+=1; continue
    plen=len(build_pattern(r['pat']))
    # find an anchor inside a function within the pattern
    m=None; off=0
    for d in range(plen):
        if fn6(a6+d) is not None:
            m=map_addr(a6+d); off=d
            if m.get('a8') is not None or d>0: break
    if not m or m.get('a8') is None:
        r['cls']='unmapped:'+(m or {}).get('why','?'); r['map']=None; res[r['cls'].split(' ')[0]]+=1; continue
    a8=m['a8']-off
    r['a8']=a8; r['name8']=m['name8']; r['exact']=m['exact']
    w,same=window_compare(a6+off,a8+off,nbytes=max(plen-off,24))
    r['same_regs']=same
    if r['status']=='ok' and r['hits8'][0]==a8:
        c='ok-verified' if same else 'ok-verified-regdiff'
    elif r['status']=='ok':
        c='ok-WRONG-SITE'
    else:
        c=r['status']+'-located'+('' if same else '-regdiff')
    r['cls']=c; res[c]+=1
json.dump(rows,open('classified.json','w'),indent=1,default=str)
for k,v in sorted(res.items()): print(v,k)
