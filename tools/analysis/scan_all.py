import sys, csv
sys.path.insert(0,'/home/claude/work')
from pe import PE, scan
from pe import load_img
class _P: pass
pe=_P(); pe.img=load_img()
rows=[l.rstrip('\n').split('\t') for l in open('/tmp/pattern_sites.tsv')]
seen={}
out=open('scan_tu8.tsv','w')
for f,ln,p,c in rows:
    if p not in seen:
        seen[p]=scan(pe.img,p,limit=3)
    r=seen[p]
    st='ok' if len(r)==1 else ('multi' if r else 'miss')
    out.write('\t'.join([st,f,ln,p,c,','.join(hex(x) for x in r)])+'\n')
