import json,sys
sys.path.insert(0,'.')
from addrmap import md, IMG6, IMG8, tok
from pe import build_pattern
def ctx_tokens(img,a,before=40,after=48):
    # decode forward from a; for before, try start offsets to sync
    fw=[tok(i,True) for i,_ in zip(md.disasm(img[a:a+after+15],a),range(12))]
    bw=None
    for s in range(before,before-16,-1):
        ins=list(md.disasm(img[a-s:a],a-s))
        if ins and ins[-1].address+ins[-1].size==a:
            bw=[tok(i,True) for i in ins][-6:]; break
    return bw,fw
rows=json.load(open('classified.json'))
for r in rows:
    if r['status']=='ok' and r['cls'].startswith(('unmapped','ok-unverified')) and r['a6']:
        a6=r['a6']; a8=r['hits8'][0]
        b6,f6=ctx_tokens(IMG6,a6); b8,f8=ctx_tokens(IMG8,a8)
        n=sum(1 for x,y in zip(f6,f8) if x==y)
        nb=sum(1 for x,y in zip(b6 or [],b8 or []) if x==y)
        ok = n>=min(len(f6),len(f8))-1 and nb>=4
        r['cls']='ok-ctxverified' if ok else 'ok-ctx-MISMATCH'
        print('%-16s %-28s %-28s fw %d/%d bw %d/%d'%(r['cls'],r['file'].split('/')[-1],r['var'],n,len(f6),nb,len(b6 or [])))
json.dump(rows,open('classified.json','w'),indent=1,default=str)
