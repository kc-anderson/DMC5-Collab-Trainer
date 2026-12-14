import re,os,sys,json
sys.path.insert(0,'/home/claude/work')
def extract(rootdir):
    rows=[]
    for root,_,files in os.walk(os.path.join(rootdir,'src')):
        for fn in files:
            if not fn.endswith(('.cpp','.hpp','.h')): continue
            p=os.path.join(root,fn)
            raw=open(p,errors='replace').read()
            # blank out comments (keep line structure) so commented-out patterns/hooks are ignored
            from cstrip import strip_comments, strip_if0
            code=strip_if0(strip_comments(raw))
            lines=code.split('\n'); rawlines=raw.split('\n')
            for i,line in enumerate(lines,1):
                for m in re.finditer(r'(?:find_addr|utility::scan|patterns?->find\w*|find_pattern\w*)\s*\(\s*[^,"]*,?\s*"([0-9A-Fa-f? ]+)"',line):
                    lhs=re.search(r'(\w+)\s*=\s*[^=]*$',line[:m.start()])
                    var=lhs.group(1) if lhs else ''
                    c=re.search(r'//(.*)',rawlines[i-1][m.end():])
                    rows.append(dict(file=os.path.relpath(p,rootdir),line=i,pat=m.group(1).strip(),var=var,comment=(c.group(1).strip() if c else '')))
    return rows
for name in sys.argv[1:]:
    r=extract('/home/claude/src/'+name)
    json.dump(r,open(f'pats_{name}.json','w'),indent=0)
    print(name,len(r))
