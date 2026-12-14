import json,sys
sys.path.insert(0,'.')
from addrmap import md, IMG6, IMG8
from sites import name8, fn8
def lines(img,a,nb=5,na=8):
    for s in range(40,8,-1):
        ins=list(md.disasm(img[a-s:a+80],a-s))
        addrs=[i.address for i in ins]
        if a in addrs:
            k=addrs.index(a); ins=ins[max(0,k-nb):k+na]; break
    else: ins=list(md.disasm(img[a:a+80],a))[:na]
    return ['%s%-7x %-34s'%('>' if i.address==a else ' ',i.address,(i.mnemonic+' '+i.op_str)[:34]) for i in ins]
plan=json.load(open('port_plan.json'))
for arg in sys.argv[1:]:
    f,var=arg.split(':')
    for r in plan:
        if r['file'].endswith(f) and r['var']==var:
            a8=r.get('a8') or (r['hits8'][0] if r.get('hits8') else None)
            print('=== %s:%d %s  pat=%s  uses=%s  TU8fn=%s'%(f,r['line'],var,r['pat'],r.get('uses'),name8(fn8(a8)) if a8 and fn8(a8) else '?'))
            L6=lines(IMG6,r['a6']) if r.get('a6') else []
            L8=lines(IMG8,a8) if a8 else []
            for k in range(max(len(L6),len(L8))):
                print('%-44s | %s'%(L6[k] if k<len(L6) else '', L8[k] if k<len(L8) else ''))
