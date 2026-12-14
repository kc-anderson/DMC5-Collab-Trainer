import sys,difflib,re
sys.path.insert(0,'/home/claude/work')
from addrmap import IMG6, IMG8, md, tok
from fuzzy import analyse, TIERS, masked, to_str
from pe import pat_to_re, build_pattern
from sites import name8, fn8
TEXT=(0x1000,0x1000+72430823)
def ctx(img,x,back=64,fw=80,regs=False):
    for s in range(back,back-16,-1):
        ins=list(md.disasm(img[x-s:x+fw],x-s))
        if any(i.address==x for i in ins):
            k=[i.address for i in ins].index(x)
            return [tok(i,regs) for i in ins[max(0,k-10):k+12]]
    return [tok(i,regs) for i in list(md.disasm(img[x:x+fw],x))[:12]]
def candidates(a6, plen):
    raw=list(IMG6[a6:a6+max(plen,16)])
    pat=' '.join('%02X'%b for b in raw)
    r,start,ins,masks=analyse(pat)
    hits=set()
    for name,kinds in TIERS:
        mp=masked(r,masks,kinds)
        if sum(1 for x in mp if x>=0)<5: continue
        rx=pat_to_re(mp)
        n=0
        for m in rx.finditer(IMG8,*TEXT):
            hits.add(m.start()); n+=1
            if n>200: break
    # also: modrm-wildcard of each instruction's modrm byte
    return hits
def search(a6, plen=16, show=True):
    c6=ctx(IMG6,a6)
    cands=candidates(a6,plen)
    scored=sorted(((difflib.SequenceMatcher(None,c6,ctx(IMG8,x)).ratio(),x) for x in cands),reverse=True)
    if show:
        for s,x in scored[:5]: print('   %.3f %x %s'%(s,x,name8(fn8(x)) if fn8(x) else '?'))
    return scored
