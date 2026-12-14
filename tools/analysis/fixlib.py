import re,sys
sys.path.insert(0,'/home/claude/work')
from port_engine import make_pattern, count_hits
from addrmap import IMG8
PORT='/home/claude/port/'
def fn_pattern(a8):
    p=make_pattern(a8,' '.join(['00']*16))
    if p: return p
    for L in range(16,160,8):
        q=' '.join('%02X'%x for x in IMG8[a8:a8+L])
        if count_hits(q)==[a8]: return q
    raise Exception('no unique pattern at %x'%a8)
def edit(path, old, new, count=1):
    p=PORT+path
    s=open(p,encoding='utf-8',errors='surrogateescape').read()
    n=s.count(old)
    assert n==count,(path,old[:100],n)
    s=s.replace(old,new); open(p,'w',encoding='utf-8',errors='surrogateescape').write(s)
def name_fix(path, var, type_name, method, a8, drop_offset=None):
    """Replace `var = m_patterns_cache->find_addr(base, "...")` by a TDB name lookup with TU8 fallback pattern."""
    p=PORT+path
    s=open(p,encoding='utf-8',errors='surrogateescape').read()
    from cstrip import strip_comments, strip_if0
    code=strip_if0(strip_comments(s))
    m=re.search(r'(\b'+re.escape(var)+r'\s*=\s*)m_patterns_cache->find_addr\(\s*base\s*,\s*"[^"]*"\s*\)',code)
    assert m,(path,var)
    fb=fn_pattern(a8)
    new=m.group(1)+'find_method_addr("%s", "%s", "%s") /* TU8: by name, fallback +%X */'%(type_name,method,fb,a8)
    s=s[:m.start()]+new+s[m.end():]
    if drop_offset is not None:
        pat=re.escape(var)+r'\.value\(\)\s*\+\s*'+drop_offset
        s,k=re.subn(pat,var+'.value()',s)
        assert k>=1,(path,var,'offset not found')
    open(p,'w',encoding='utf-8',errors='surrogateescape').write(s)
    return fb

def repattern(path, line, old_pat, a8, min_len=None):
    """Replace pattern string on given line with a unique TU8 pattern starting at a8."""
    p=make_pattern(a8, old_pat, min_len)
    assert p, ('no pattern',path,line,hex(a8))
    fp=PORT+path
    L=open(fp,encoding='utf-8',errors='surrogateescape').read().split('\n')
    assert '"'+old_pat+'"' in L[line-1], (path,line)
    L[line-1]=L[line-1].replace('"'+old_pat+'"','"'+p+'"',1)+' // TU8: DevilMayCry5.exe+%X'%a8
    open(fp,'w',encoding='utf-8',errors='surrogateescape').write('\n'.join(L))
    return p
