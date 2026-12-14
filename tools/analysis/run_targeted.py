import json,sys,pickle
sys.path.insert(0,'.')
import targeted
from sites import fn6
rows=json.load(open('classified.json'))
T=set()
for r in rows:
    if r['cls'].startswith('unmapped:TU6'):
        f=fn6(r['a6']) or None
        if f: T.add(f)
print('targets',len(T))
for rnd in range(3):
    add=targeted.extend(sorted(T))
    print('round',rnd,'added',len(add))
    for a,(x,s1,s2) in add.items(): print('  %x -> %x  %.3f (2nd %.3f)'%(a,x,s1,s2))
    if not add: break
left=[t for t in T if t not in targeted.M]
print('still unmatched',len(left))
for t in left[:40]: targeted.best(t,verbose=True)
pickle.dump(targeted.M,open('fmatch.pkl','wb'))
