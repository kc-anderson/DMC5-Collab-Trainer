"""Per-site porting analysis: offsets used relative to each pattern, hook spans, new TU8 patterns."""
import json, re, sys, os, collections
sys.path.insert(0, '/home/claude/work')
from addrmap import map_addr, md, IMG6, IMG8, tok
from pe import build_pattern, pat_to_re
from capstone import x86 as X

SRC = '/home/claude/port/'
TEXT_END8 = 0x1000 + 72430823
DISABLED = {l.strip().rstrip('>') for l in open('/tmp/disabled.txt')}

NUM = r'(0x[0-9A-Fa-f]+|\d+)'


def num(s):
    return int(s, 16) if s.lower().startswith('0x') else int(s)


def offset_uses(path, var):
    """Find integer offsets added to var in this file, plus hook lengths."""
    raw = open(path, errors='replace').read()
    from cstrip import strip_comments, strip_if0
    src = strip_if0(strip_comments(raw))
    uses = []
    v = re.escape(var)
    # var.value() + a (+ b ...)  /  var.value() - a
    for m in re.finditer(v + r'(?:\.value\(\)|\.value_or\([^)]*\)|)\s*([+-])\s*' + NUM + r'((?:\s*[+-]\s*' + NUM + r')*)', src):
        sign = 1 if m.group(1) == '+' else -1
        tot = sign * num(m.group(2))
        for mm in re.finditer(r'([+-])\s*' + NUM, m.group(3)):
            tot += (1 if mm.group(1) == '+' else -1) * num(mm.group(2))
        uses.append(('off', tot, src[:m.start()].count('\n') + 1))
    # var += a
    for m in re.finditer(r'\b' + v + r'\s*\+=\s*' + NUM, src):
        uses.append(('off', num(m.group(1)), src[:m.start()].count('\n') + 1))
    # install_hook_absolute(var.value() [+ k], hook, detour, &ret, len)
    for m in re.finditer(r'install_hook_absolute\(\s*' + v + r'(?:\.value\(\))?\s*(?:\+\s*' + NUM + r')?\s*,[^,]+,[^,]+,[^,]+,\s*' + NUM + r'\s*\)', src):
        base = num(m.group(1)) if m.group(1) else 0
        uses.append(('hook', (base, num(m.group(2))), src[:m.start()].count('\n') + 1))
    # FunctionHook(var.value() + k, ...)
    for m in re.finditer(r'FunctionHook>\(\s*\*?' + v + r'(?:\.value\(\))?\s*(?:\+\s*' + NUM + r')?\s*,', src):
        base = num(m.group(1)) if m.group(1) else 0
        uses.append(('fhook', base, src[:m.start()].count('\n') + 1))
    return uses


def ins_at(img, a):
    return next(md.disasm(img[a:a + 16], a), None)


def span_ok(a6, a8, length):
    """Instructions covering [a, a+length) must decode identically (with regs) in TU6 and TU8.
    (Spans that were already off-boundary in TU6 are accepted if TU8 is byte-for-byte equivalent.)"""
    t6, t8 = [], []
    p = a6
    while p < a6 + length:
        i = ins_at(IMG6, p)
        if not i:
            return False, 'undecodable TU6'
        t6.append((tok(i, True), i.size))
        p += i.size
    q = a8
    while q < a8 + length:
        i = ins_at(IMG8, q)
        if not i:
            return False, 'undecodable TU8'
        t8.append((tok(i, True), i.size))
        q += i.size
    if p - a6 != q - a8:
        return False, 'span boundary differs (TU6 %d, TU8 %d, want %d)' % (p - a6, q - a8, length)
    if t6 != t8:
        return False, 'span differs: TU6 %s | TU8 %s' % ([x[0] for x in t6], [x[0] for x in t8])
    return True, ''


def local_map(a6x, near8, radius=0x3000):
    """Map a TU6 instruction address by searching its masked instruction context near a TU8 address."""
    ins = []
    p = a6x
    for _ in range(6):
        i = ins_at(IMG6, p)
        if not i:
            break
        ins.append(tok(i, False))
        p += i.size
    best = []
    lo = max(0x1000, near8 - radius)
    q = lo
    # linear sweep over byte offsets: decode at each start where first token matches
    for start in range(lo, near8 + radius):
        i = ins_at(IMG8, start)
        if not i or tok(i, False) != ins[0]:
            continue
        q = start + i.size
        ok = True
        for t in ins[1:]:
            j = ins_at(IMG8, q)
            if not j or tok(j, False) != t:
                ok = False
                break
            q += j.size
        if ok:
            best.append(start)
            if len(best) > 1:
                break
    return best[0] if len(best) == 1 else None


def count_hits(p, limit=3):
    r = pat_to_re(p)
    res = []
    for m in r.finditer(IMG8, 0x1000, TEXT_END8):
        res.append(m.start())
        if len(res) >= limit:
            break
    return res


def make_pattern(a8, old_pat, min_len=None):
    """Build a unique TU8 pattern starting at a8. Keep old wildcard positions, wildcard rel32/rip."""
    raw = build_pattern(old_pat)
    n = max(len(raw), min_len or 0)
    for extra in range(0, 48, 4):
        L = n + extra
        b = list(IMG8[a8:a8 + L])
        mask = set(i for i, x in enumerate(raw) if x < 0)
        # wildcard rel32 / rip displacements inside the window
        p = a8
        while p < a8 + L:
            i = ins_at(IMG8, p)
            if not i:
                break
            if i.disp_size and any(op.type == X.X86_OP_MEM and op.mem.base == X.X86_REG_RIP for op in i.operands):
                mask |= set(range(p - a8 + i.disp_offset, p - a8 + i.disp_offset + i.disp_size))
            if (i.group(X.X86_GRP_CALL) or i.group(X.X86_GRP_JUMP)) and i.imm_size == 4:
                mask |= set(range(p - a8 + i.imm_offset, p - a8 + i.imm_offset + 4))
            p += i.size
        pat = ' '.join('?' if k in mask else '%02X' % b[k] for k in range(L))
        h = count_hits(pat)
        if len(h) == 1 and h[0] == a8:
            return pat
    # fallback: exact bytes (no wildcards except the old ones), grow until unique
    for L in range(n, n + 96, 4):
        mask = set(i for i, x in enumerate(raw) if x < 0)
        b = IMG8[a8:a8 + L]
        pat = ' '.join('?' if k in mask else '%02X' % b[k] for k in range(L))
        h = count_hits(pat)
        if len(h) == 1 and h[0] == a8:
            return pat
    return None


def analyse(r):
    path = SRC + r['file']
    stem = os.path.splitext(os.path.basename(r['file']))[0]
    r['enabled'] = stem not in DISABLED
    a6, a8 = r.get('a6'), r.get('a8')
    if r['status'] == 'ok' and r['cls'] in ('ok-ctxverified',) and not a8:
        a8 = r['hits8'][0]
    r['a8'] = a8
    if not a6 or not a8:
        r['port'] = 'manual'
        r['why'] = r['cls']
        return r
    probs = []
    uses = offset_uses(path, r['var']) if r['var'] else []
    r['uses'] = uses
    k = next((u[1] if u[0] == 'fhook' else u[1][0] for u in uses if u[0] in ('fhook', 'hook')), 0)
    if k:
        m = map_addr(a6 + k)
        if m.get('a8') is not None:
            a8 = m['a8'] - k
            r['a8'] = a8
    for kind, val, line in uses:
        if kind == 'off':
            if val == 0:
                continue
            m = map_addr(a6 + val)
            got = m.get('a8')
            if got is None:
                got = local_map(a6 + val, a8 + val)
                m['a8'] = got
            if got != a8 + val:
                probs.append('offset %+#x (line %d): TU6->%s, expected %#x' % (val, line, hex(m['a8']) if m.get('a8') else m.get('why'), a8 + val))
        elif kind == 'hook':
            base, ln = val
            ok, why = span_ok(a6 + base, a8 + base, ln)
            if not ok:
                probs.append('hook@%+#x len %d (line %d): %s' % (base, ln, line, why))
        elif kind == 'fhook':
            m = map_addr(a6 + val)
            if m.get('a8') != a8 + val:
                probs.append('FunctionHook@%+#x (line %d) maps elsewhere' % (val, line))
    r['problems'] = probs
    need_pat = not (r['status'] == 'ok' and r['hits8'] and r['hits8'][0] == a8)
    if need_pat:
        np_ = make_pattern(a8, r['pat'])
        r['new_pat'] = np_
        if not np_:
            probs.append('could not build unique TU8 pattern')
    if probs:
        r['port'] = 'manual'
    else:
        r['port'] = 'auto' if need_pat else 'unchanged'
    return r


if __name__ == '__main__':
    rows = json.load(open('/home/claude/work/classified.json'))
    out = [analyse(r) for r in rows]
    json.dump(out, open('/home/claude/work/port_plan.json', 'w'), indent=1, default=str)
    c = collections.Counter((r['enabled'], r['port']) for r in out)
    for k, v in sorted(c.items()):
        print(v, k)
