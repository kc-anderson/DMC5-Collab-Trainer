"""Targeted matching for specific unmatched TU6 functions using neighbourhood + callers/callees + similarity."""
import sys, bisect, collections, difflib, pickle, functools
sys.path.insert(0, '/home/claude/work')
from sites import M, F6, F8, S6, S8
from addrmap import dis, tok

f6, f8 = F6['f'], F8['f']
callers6 = collections.defaultdict(set)
callers8 = collections.defaultdict(set)
for a, v in f6.items():
    for c in v[3]:
        callers6[c].add(a)
for a, v in f8.items():
    for c in v[3]:
        callers8[c].add(a)
matched6 = sorted(M.keys())
REV = {b: a for a, b in M.items()}


from addrmap import md, IMG6, IMG8, END6, END8


@functools.lru_cache(3000)
def toks(which, a):
    img, ends = (IMG6, END6) if which == 6 else (IMG8, END8)
    return tuple(tok(i, False) for i in md.disasm(img[a:ends[a]], a))


def sim(a6, a8):
    t6, t8 = toks(6, a6), toks(8, a8)
    if not t6 or not t8:
        return 0
    if max(len(t6), len(t8)) > 4 * min(len(t6), len(t8)):
        return 0
    return difflib.SequenceMatcher(None, t6, t8, autojunk=False).ratio()


def candidates(a6):
    c = set()
    # layout window between nearest matched neighbours
    k = bisect.bisect_left(matched6, a6)
    lo6 = matched6[k - 1] if k > 0 else None
    hi6 = matched6[k] if k < len(matched6) else None
    if lo6 is not None and hi6 is not None:
        lo8, hi8 = M[lo6], M[hi6]
        if lo8 < hi8 and hi8 - lo8 < 0x40000:
            i = bisect.bisect_right(S8, lo8)
            while i < len(S8) and S8[i] < hi8:
                if S8[i] not in REV:
                    c.add(S8[i])
                i += 1
    # via callers: callees of matched callers' counterparts
    for caller in callers6.get(a6, ()):
        if caller in M:
            for x in f8[M[caller]][3]:
                if x in f8 and x not in REV:
                    c.add(x)
    # via callees: callers of matched callees' counterparts
    for callee in f6[a6][3]:
        if callee in M:
            for x in callers8.get(M[callee], ()):
                if x not in REV:
                    c.add(x)
    return c


def bag(which, a):
    return collections.Counter(toks(which, a))


def jacc(b1, b2):
    inter = sum((b1 & b2).values())
    uni = sum((b1 | b2).values())
    return inter / uni if uni else 0


def best(a6, verbose=False):
    cs = candidates(a6)
    b6 = bag(6, a6)
    n6 = sum(b6.values())
    pre = []
    cs = [x for x in cs if f8[x][2] and max(n6, f8[x][2]) <= 2 * min(n6, f8[x][2]) + 4]
    cs = sorted(cs, key=lambda x: abs(f8[x][2] - n6))[:150]
    for x in cs:
        pre.append((jacc(b6, bag(8, x)), x))
    pre.sort(reverse=True)
    scored = sorted(((sim(a6, x), x) for j, x in pre[:6]), reverse=True)
    if verbose:
        print(hex(a6), [(round(s, 3), hex(x)) for s, x in scored[:5]])
    if not scored:
        return None, 0, 0
    s1 = scored[0][0]
    s2 = scored[1][0] if len(scored) > 1 else 0
    return scored[0][1], s1, s2


def extend(targets, thresh=0.6, margin=0.1):
    added = {}
    for a6 in targets:
        if a6 in M:
            continue
        x, s1, s2 = best(a6)
        if x is not None and s1 >= thresh and s1 - s2 >= margin:
            M[a6] = x
            REV[x] = a6
            added[a6] = (x, s1, s2)
    return added
