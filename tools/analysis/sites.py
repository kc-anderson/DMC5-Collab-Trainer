import json, pickle, bisect, collections, sys
sys.path.insert(0, '/home/claude/work')
F6 = pickle.load(open('/home/claude/work/tu6_full.pkl', 'rb'))
F8 = pickle.load(open('/home/claude/work/tu8_full.pkl', 'rb'))
M = pickle.load(open('/home/claude/work/fmatch.pkl', 'rb'))
S6, E6 = list(map(int, F6['starts'])), list(map(int, F6['ends']))
S8, E8 = list(map(int, F8['starts'])), list(map(int, F8['ends']))
meth = json.load(open('/home/claude/work/tu8_methods.json'))
names8 = collections.defaultdict(list)
for rva, t, n in meth:
    names8[rva].append(t + '::' + n)


def containing(S, E, a):
    k = bisect.bisect_right(S, a) - 1
    if k >= 0 and S[k] <= a < E[k]:
        return S[k]
    return None


def fn6(a):
    return containing(S6, E6, a)


def fn8(a):
    return containing(S8, E8, a)


def name8(a):
    l = names8.get(a, [])
    return l[0] if l else '?'


if __name__ == '__main__':
    rows = json.load(open('/home/claude/work/pats_v123c.json'))
    h6 = json.load(open('/home/claude/work/tu6_pathits.json'))
    st = {}
    for l in open('/home/claude/work/scan_tu8.tsv'):
        s, f, ln, p, c, a = l.rstrip('\n').split('\t')
        st[(f, int(ln))] = (s, [int(x, 16) for x in a.split(',') if x])
    stats = collections.Counter()
    out = []
    for r in rows:
        s, hits8 = st[(r['file'], r['line'])]
        hits6 = h6[r['pat']]
        a6 = hits6[0] if len(hits6) == 1 else None
        f6 = fn6(a6) if a6 else None
        f8 = M.get(f6) if f6 else None
        verdict = None
        if s == 'ok':
            g8 = fn8(hits8[0])
            if f8 is None:
                verdict = 'ok-unverified'
            elif g8 == f8 and (hits8[0] - f8) >= 0:
                verdict = 'ok-samefn'
            else:
                verdict = 'ok-DIFFERENT-FN'
        else:
            verdict = s + ('-fnmapped' if f8 else ('-nofn6' if not f6 else '-fnunmapped'))
        stats[verdict] += 1
        r.update(status=s, a6=a6, f6=f6, f8=f8, verdict=verdict, hits8=hits8, name8=name8(f8) if f8 else '')
        out.append(r)
    json.dump(out, open('/home/claude/work/sites.json', 'w'), indent=1)
    print(stats)
