import json,sys,collections
sys.path.insert(0,'.')
from addrmap import md, IMG6, IMG8, tok
def window(img,a,nb=8,na=10):
    fw=[tok(i,True) for i,_ in zip(md.disasm(img[a:a+120],a),range(na))]
    bw=[]
    for s in range(64,40,-1):
        ins=list(md.disasm(img[a-s:a],a-s))
        if ins and ins[-1].address+ins[-1].size==a:
            bw=[tok(i,True) for i in ins][-nb:]; break
    return bw,fw
plan=json.load(open('port_plan.json'))
out=[]
for r in plan:
    if not r['enabled'] or r['port']=='manual' or not r.get('a8'): continue
    for kind,val,line in r.get('uses',[]):
        if kind!='hook': continue
        base,ln=val
        b6,f6=window(IMG6,r['a6']+base); b8,f8=window(IMG8,r['a8']+base)
        fd=[k for k,(x,y) in enumerate(zip(f6,f8)) if x!=y]
        bd=[k for k,(x,y) in enumerate(zip(b6[::-1],b8[::-1])) if x!=y]
        if fd or bd:
            out.append((r['file'].split('/')[-1],r['var'],line,r['port'],fd[:3],bd[:3]))
for o in out: print(o)
print(len(out))
json.dump(out,open('ctx_regdiff.json','w'))
