import sys,bisect,difflib
sys.path.insert(0,'/home/claude/work')
from sites import M, name8, fn8
from addrmap import IMG6, IMG8, md, tok
K6=sorted(M.keys())
def window8(a6, span=4):
    k=bisect.bisect_right(K6,a6)
    los=[M[x] for x in K6[max(0,k-span):k]]; his=[M[x] for x in K6[k:k+span]]
    cands=sorted(los+his)
    # robust: median-ish neighbours
    lo=sorted(los)[len(los)//2] if los else None; hi=sorted(his)[len(his)//2] if his else None
    return lo,hi
def seq(img,a,n=10):
    return [tok(i,False) for i,_ in zip(md.disasm(img[a:a+n*15],a),range(n))]
def back(img,a,n=8):
    for s in range(n*7,n*7-20,-1):
        ins=list(md.disasm(img[a-s:a],a-s))
        if ins and ins[-1].address+ins[-1].size==a: return [tok(i,False) for i in ins][-n:]
    return []
def nbmap(a6, maxspan=0x60000, show=True):
    lo,hi=window8(a6)
    if lo is None or hi is None or not lo<hi or hi-lo>maxspan:
        lo=(lo or hi)-0x8000; hi=(hi or lo)+0x8000
    f6=seq(IMG6,a6); b6=back(IMG6,a6)
    first=f6[0]
    best=[]
    p=lo
    while p<hi:
        i=next(md.disasm(IMG8[p:p+15],p),None)
        if i and tok(i,False)==first:
            s1=difflib.SequenceMatcher(None,f6,seq(IMG8,p)).ratio()
            if s1>0.6:
                s2=difflib.SequenceMatcher(None,b6,back(IMG8,p)).ratio()
                best.append((s1+s2,p))
        p+=1
    best.sort(reverse=True)
    if show:
        print('  window %x-%x'%(lo,hi), [(round(s,2),hex(x)) for s,x in best[:4]])
    return best
