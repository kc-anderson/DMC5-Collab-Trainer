import sys,numpy as np,pickle,time
sys.path.insert(0,'.')
from pe import PE
from fnfeat import fn_map, features, tok_hash
from multiprocessing import Pool
name,exe,rlo,rhi=sys.argv[1],sys.argv[2],int(sys.argv[3],16),int(sys.argv[4],16)
pe=PE(exe); img=pe.img
pd=[s for s in pe.secs if s[0]=='.pdata'][0]
starts,ends=fn_map(img,pd[1],pd[2])
te=pe.text[1]+pe.text[2]
q=np.frombuffer(img[rlo:rhi],dtype='<u8')
seq=[int(v-0x140000000) if 0x140001000<=v<0x140000000+te else -1 for v in q]
targets=sorted(set(x for x in seq if x>0))
def fend(a):
    k=np.searchsorted(starts,a)
    if k<len(starts) and starts[k]==a: return int(ends[k])
    return None
G=None
def work(a):
    e=fend(a)
    if e is None: return a,(None,0)
    toks=features(img,a,e)
    return a,(tok_hash(toks),e-a)
t=time.time()
with Pool(2) as p: res=dict(p.map(work,targets,chunksize=500))
print(name,len(seq),len(targets),time.time()-t)
pickle.dump({'seq':seq,'feat':res,'starts':starts,'ends':ends,'rlo':rlo},open(name+'_table.pkl','wb'))
