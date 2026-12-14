import pickle, collections, difflib, numpy as np, json, sys

F6 = pickle.load(open('/home/claude/work/tu6_full.pkl', 'rb'))
F8 = pickle.load(open('/home/claude/work/tu8_full.pkl', 'rb'))
f6, f8 = F6['f'], F8['f']


def build():
    h6 = collections.defaultdict(list)
    h8 = collections.defaultdict(list)
    for a, v in f6.items():
        h6[v[0]].append(a)
    for a, v in f8.items():
        h8[v[0]].append(a)
    m = {}
    for h, l in h6.items():
        if len(l) == 1 and len(h8.get(h, [])) == 1:
            m[l[0]] = h8[h][0]
    return m


def propagate(m):
    rev = {b: a for a, b in m.items()}
    callers6 = collections.defaultdict(set)
    callers8 = collections.defaultdict(set)
    for a, v in f6.items():
        for c in v[3]:
            callers6[c].add(a)
    for a, v in f8.items():
        for c in v[3]:
            callers8[c].add(a)

    def add(a, b):
        if a in m or b in rev or a not in f6 or b not in f8:
            return False
        # sanity: sizes within factor 2
        s6, s8 = f6[a][1], f8[b][1]
        if not (0.5 <= (s8 + 16) / (s6 + 16) <= 2.0):
            return False
        m[a] = b
        rev[b] = a
        return True

    changed = True
    rounds = 0
    while changed:
        changed = False
        rounds += 1
        for a, b in list(m.items()):
            c6, c8 = f6[a][3], f8[b][3]
            if not c6 or not c8:
                continue
            if len(c6) == len(c8):
                for x, y in zip(c6, c8):
                    if add(x, y):
                        changed = True
            else:
                t6 = [f6[x][0] if x in f6 else 'ext' for x in c6]
                t8 = [f8[y][0] if y in f8 else 'ext' for y in c8]
                sm = difflib.SequenceMatcher(None, t6, t8, autojunk=False)
                for tag, i1, i2, j1, j2 in sm.get_opcodes():
                    if tag in ('equal',) or (tag == 'replace' and i2 - i1 == j2 - j1):
                        for k in range(i2 - i1):
                            if add(c6[i1 + k], c8[j1 + k]):
                                changed = True
        # caller propagation: unmatched function whose matched-caller sets correspond uniquely
        for a, b in list(m.items()):
            pass
    return m, rounds


if __name__ == '__main__':
    m = build()
    print('exact unique matches', len(m))
    m, r = propagate(m)
    print('after propagation', len(m), 'rounds', r)
    pickle.dump(m, open('/home/claude/work/fmatch.pkl', 'wb'))
