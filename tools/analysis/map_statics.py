import json,sys,re,numpy as np,collections
sys.path.insert(0,'.')
from sites import M, name8, fn8
from addrmap import map_addr, md, IMG6, IMG8
from capstone import x86 as X
rows=json.load(open('statics.json'))
T6=(0x1000,0x1000+0x45e6f07)
def xrefs6(target,limit=12):
    # find rip-relative disp32 that resolve to target: scan for 4-byte values v where insn_end + v == target
    res=[]
    text=IMG6[T6[0]:T6[1]]
    arr=np.frombuffer(text[:len(text)//4*4*0+ (len(text)-3)],dtype=np.uint8)
    # brute: for each offset o, disp=int32 at o; candidate insn end e in o+4..o+5 (imm8 after) -> check e+disp==target
    import struct
    a=np.frombuffer(text,dtype=np.uint8)
    d=(a[:-3].astype(np.int64)|(a[1:-2].astype(np.int64)<<8)|(a[2:-1].astype(np.int64)<<16)|(a[3:].astype(np.int64)<<24))
    d=np.where(d>=2**31,d-2**32,d)
    pos=np.arange(len(d))+T6[0]
    for extra in (4,5,8):
        hits=np.nonzero(pos+extra+d==target)[0]
        for h in hits[:limit]:
            res.append((int(pos[h]),extra))
    return res
def map_data(target):
    votes=collections.Counter()
    for dpos,extra in xrefs6(target):
        # find instruction containing dpos: try starts dpos-1..dpos-7
        for s in range(dpos-7,dpos):
            i=next(md.disasm(IMG6[s:s+16],s),None)
            if i and i.disp_size==4 and s+i.disp_offset==dpos and any(op.type==X.X86_OP_MEM and op.mem.base==X.X86_REG_RIP for op in i.operands):
                m=map_addr(s)
                if m.get('a8') is not None:
                    j=next(md.disasm(IMG8[m['a8']:m['a8']+16],m['a8']),None)
                    if j and j.disp_size==4:
                        votes[j.address+j.size+j.disp]+=1
                break
    return votes
out=[]
for r in rows:
    a=r['rva']
    if r['sec']=='.text':
        if a in M: t8=M[a]; how='fnmatch'
        else:
            m=map_addr(a); t8=m.get('a8'); how='insn-align' if t8 else m.get('why')
        r['tu8']=t8; r['how']=how; r['name8']=name8(fn8(t8)) if t8 and fn8(t8) else ''
    else:
        v=map_data(a)
        r['votes']={hex(k):n for k,n in v.most_common(3)}
        if v:
            (k,n),=v.most_common(1); r['tu8']=k if n==sum(v.values()) or n>=3 else None; r['how']='xref %d/%d'%(n,sum(v.values()))
        else: r['tu8']=None; r['how']='no xrefs mapped'
    print('%-40s %4d %x -> %s  [%s] %s'%(r['file'][-40:],r['line'],a,hex(r['tu8']) if r.get('tu8') else None,r['how'],r.get('name8','')[:60] or r.get('votes','')))
json.dump(rows,open('statics_mapped.json','w'),indent=1)
