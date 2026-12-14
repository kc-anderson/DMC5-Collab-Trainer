"""Fuzzy re-derivation of x64 AOB patterns.

Given an old pattern (bytes of old code), disassemble it, then build progressively
looser masks and scan the new image:
  t1: wildcard call/jmp/jcc relative targets and RIP-relative displacements
  t2: + memory displacements (struct field offsets)
  t3: + immediates
  t4: + short-jump rel8 and leading/trailing partial bytes
Reports per tier the number of matches (capped) so the loosest still-unique tier
can be chosen, along with which fields differ in the new code.
"""
import sys, re
sys.path.insert(0, '/home/claude/work')
from pe import build_pattern, pat_to_re, load_img
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone import x86 as X

md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True

TEXT_START, TEXT_END = 0x1000, 0x1000 + 72430823


def decode_runs(b):
    """Return (start_offset, list of instructions) for the best alignment."""
    best = None
    for start in range(0, min(8, len(b))):
        ins = list(md.disasm(b[start:], start))
        cov = sum(i.size for i in ins)
        end = start + cov
        # prefer decodings that cover up to near the end of the pattern
        score = (cov, -start)
        if best is None or score > best[0]:
            best = (score, start, ins)
    return best[1], best[2]


def field_masks(ins):
    """Return dict kind -> set(byte offsets relative to pattern) for an instruction."""
    out = {'rel': set(), 'rip': set(), 'disp': set(), 'imm': set(), 'rel8': set()}
    base = ins.address
    try:
        enc = ins.disp_offset, ins.disp_size, ins.imm_offset, ins.imm_size
    except Exception:
        enc = (0, 0, 0, 0)
    disp_off, disp_size, imm_off, imm_size = enc
    is_branch = ins.group(X.X86_GRP_JUMP) or ins.group(X.X86_GRP_CALL)
    rip = any(op.type == X.X86_OP_MEM and op.mem.base == X.X86_REG_RIP for op in ins.operands)
    if disp_size:
        k = 'rip' if rip else 'disp'
        out[k] |= set(range(base + disp_off, base + disp_off + disp_size))
    if imm_size:
        if is_branch:
            k = 'rel' if imm_size == 4 else 'rel8'
        else:
            k = 'imm'
        out[k] |= set(range(base + imm_off, base + imm_off + imm_size))
    return out


def analyse(pat):
    raw = build_pattern(pat)
    b = bytes(0 if x < 0 else x for x in raw)
    start, ins = decode_runs(b)
    masks = {'rel': set(), 'rip': set(), 'disp': set(), 'imm': set(), 'rel8': set(), 'edge': set()}
    covered = set()
    for i in ins:
        fm = field_masks(i)
        for k, v in fm.items():
            masks[k] |= v
        covered |= set(range(i.address, i.address + i.size))
    # bytes not covered by a full instruction (leading partial / trailing partial)
    masks['edge'] = set(range(len(raw))) - covered
    # a trailing instruction cut off by the pattern end: capstone stops, so those are 'edge'
    return raw, start, ins, masks


TIERS = [
    ('t1', ('rel', 'rip')),
    ('t2', ('rel', 'rip', 'disp')),
    ('t3', ('rel', 'rip', 'disp', 'imm')),
    ('t4', ('rel', 'rip', 'disp', 'imm', 'rel8', 'edge')),
]


def masked(raw, masks, kinds):
    m = set()
    for k in kinds:
        m |= masks[k]
    return [(-1 if i in m else x) for i, x in enumerate(raw)]


def find(img, p, limit=4):
    r = pat_to_re(p)
    res = []
    for mm in r.finditer(img, TEXT_START, TEXT_END):
        res.append(mm.start())
        if len(res) >= limit:
            break
    return res


def to_str(p):
    return ' '.join('?' if x < 0 else '%02X' % x for x in p)


def fuzzy(pat, img=None):
    img = img or load_img()
    raw, start, ins, masks = analyse(pat)
    results = []
    for name, kinds in TIERS:
        mp = masked(raw, masks, kinds)
        if sum(1 for x in mp if x >= 0) < 6:
            results.append((name, to_str(mp), None))
            continue
        hits = find(img, mp)
        results.append((name, to_str(mp), hits))
    return raw, ins, masks, results


def diff_at(img, raw, addr):
    new = img[addr:addr + len(raw)]
    return [(i, raw[i], new[i]) for i in range(len(raw)) if raw[i] >= 0 and raw[i] != new[i]]


if __name__ == '__main__':
    img = load_img()
    for p in sys.argv[1:]:
        raw, ins, masks, res = fuzzy(p, img)
        print(p)
        for i in ins:
            print('   %02x %-24s %s %s' % (i.address, i.bytes.hex(' '), i.mnemonic, i.op_str))
        for name, mp, hits in res:
            print('  ', name, len(hits) if hits is not None else '-', [hex(h) for h in (hits or [])])
