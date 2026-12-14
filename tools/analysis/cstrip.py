def strip_comments(src):
    """Blank C/C++ comments (keeping newlines), respecting string and char literals."""
    out=[]; i=0; n=len(src)
    while i<n:
        c=src[i]
        if c=='"' or c=="'":
            q=c; j=i+1
            while j<n and src[j]!=q:
                if src[j]=='\\': j+=1
                if j<n and src[j]=='\n': break
                j+=1
            out.append(src[i:j+1]); i=j+1
        elif src.startswith('//',i):
            j=src.find('\n',i); j=n if j<0 else j
            out.append(' '*(j-i)); i=j
        elif src.startswith('/*',i):
            j=src.find('*/',i+2); j=n if j<0 else j+2
            out.append(''.join('\n' if ch=='\n' else ' ' for ch in src[i:j])); i=j
        else:
            out.append(c); i+=1
    return ''.join(out)


def strip_if0(src):
    """Blank '#if 0' ... '#else'/'#endif' regions (nesting aware)."""
    lines = src.split('\n')
    out = []
    depth = 0      # nesting inside an #if 0 region
    for l in lines:
        t = l.strip()
        if depth == 0:
            if t.startswith('#if 0'):
                depth = 1
                out.append('')
                continue
            out.append(l)
        else:
            if t.startswith('#if'):
                depth += 1
            elif t.startswith('#endif'):
                depth -= 1
            elif t.startswith('#else') and depth == 1:
                depth = 0
            out.append('')
    return '\n'.join(out)
