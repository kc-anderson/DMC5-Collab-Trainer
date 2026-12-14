import re,os,json,sys,bisect
sys.path.insert(0,'.')
from sites import fn6, S6
from addrmap import map_addr, md, IMG6
set_S6=set(S6)
DIS={l.strip().rstrip('>') for l in open('/tmp/disabled.txt')}
secs6=[('.text',0x1000,0x45e6f07),('.rdata',0x45e8000,0xac2f32),('.data',0x50ab000,0x2f66850)]
def sec(a):
    for n,va,vs in secs6:
        if va<=a<va+vs: return n
rows=[]
for root,_,files in os.walk('/home/claude/port/src'):
    for fn in files:
        if not fn.endswith(('.cpp','.hpp','.h')) or fn in ('stb_image.h','stb_image_resize.h','logo.hpp','dmc5font.hpp','icons.hpp','LicenseStrings.hpp'): continue
        if os.path.splitext(fn)[0] in DIS: continue
        p=os.path.join(root,fn)
        if '/fw-imgui/' in p or '/ImGuiExtensions/' in p: continue
        for i,l in enumerate(open(p,errors='replace'),1):
            code=l.split('//')[0]
            if re.search(r'\bcmp\b|playermoveid|case\s|\[\s*r|\[\s*e[a-z]{2}|movss|mov\s',code,re.I): continue
            for m in re.finditer(r'0x0*([1-9A-Fa-f][0-9A-Fa-f]{5,6})\b',code):
                a=int(m.group(1),16)
                if not (0x100000<=a<0x8400000): continue
                s=sec(a)
                if not s: continue
                kind='fnstart' if (s=='.text' and a in set_S6) else s
                rows.append(dict(file=os.path.relpath(p,'/home/claude/port'),line=i,rva=a,sec=s,code=code.strip()[:140]))


import collections
print(len(rows), collections.Counter(r['sec'] for r in rows))
for r in rows:
    r['fnstart']= r['rva'] in set_S6
json.dump(rows,open('/home/claude/work/statics.json','w'),indent=1)
for r in rows: print('%-45s %5d %-6s %-5s %x  %s'%(r['file'][-45:],r['line'],r['sec'],r['fnstart'],r['rva'],r['code'][:80]))
