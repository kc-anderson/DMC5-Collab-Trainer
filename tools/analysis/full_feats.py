import sys,numpy as np,pickle,time
sys.path.insert(0,'.')
from pe import PE
from fnfeat import fn_map, norm_ins, tok_hash, md
from multiprocessing import Pool
name,exe=sys.argv[1],sys.argv[2]
pe=PE(exe); img=pe.img
pd=[s for s in pe.secs if s[0]=='.pdata'][0]
starts,ends=fn_map(img,pd[1],pd[2])
# dedupe chained entries: keep unique starts
u,idx=np.unique(starts,return_index=True)
starts=u; ends=ends[idx]
def work(k):
    a=int(starts[k]); e=int(ends[k])
    toks=[];calls=[]
    for i in md.disasm(img[a:e],a):
        toks.append(norm_ins(i))
        if i.mnemonic=='call' and i.operands and i.operands[0].type==2:
            calls.append(int(i.operands[0].imm))
        elif i.mnemonic=='jmp' and i.operands and i.operands[0].type==2 and not (a<=i.operands[0].imm<e):
            calls.append(int(i.operands[0].imm))
    return a,(tok_hash(toks),e-a,len(toks),calls)
t=time.time()
with Pool(2) as p: res=dict(p.map(work,range(len(starts)),chunksize=2000))
print(name,len(starts),time.time()-t)
pickle.dump({'starts':starts,'ends':ends,'f':res},open(name+'_full.pkl','wb'))
