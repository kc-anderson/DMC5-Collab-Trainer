import json,sys
sys.path.insert(0,'.')
from addrmap import md, IMG6, IMG8, map_addr
from sites import name8, fn8, fn6, M
def dis(img,a,n=14,back=24):
    out=[]
    for s in range(back,back-16,-1):
        ins=list(md.disasm(img[a-s:a+120],a-s))
        if any(i.address==a for i in ins):
            k=[i.address for i in ins].index(a)
            ins=ins[max(0,k-5):k+n]; break
    else:
        ins=list(md.disasm(img[a:a+120],a))[:n]
    for i in ins: out.append('%s %8x  %-30s %s %s'%('>' if i.address==a else ' ',i.address,i.bytes.hex(' '),i.mnemonic,i.op_str))
    return '\n'.join(out)
plan=json.load(open('port_plan.json'))
for arg in sys.argv[1:]:
    f,var=arg.split(':')
    for r in plan:
        if r['file'].endswith(f) and r['var']==var:
            print('=====',r['file'],r['line'],var,r['cls'],r.get('problems'))
            print('pattern:',r['pat'],' uses:',r.get('uses'))
            if r.get('a6'):
                print('-- TU6 @%x'%r['a6']); print(dis(IMG6,r['a6']))
                m=map_addr(r['a6']); print('-- mapped:',hex(m['a8']) if m.get('a8') else m.get('why'), name8(fn8(m['a8'])) if m.get('a8') and fn8(m['a8']) else '')
                if m.get('a8'): print(dis(IMG8,m['a8']))
            for h in r.get('hits8') or []:
                print('-- TU8 hit @%x %s'%(h,name8(fn8(h)) if fn8(h) else '')); print(dis(IMG8,h))
