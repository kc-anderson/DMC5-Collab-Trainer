"""Map a TU6 code address to TU8 via function match + instruction alignment."""
import sys, difflib, functools
sys.path.insert(0, '/home/claude/work')
from sites import fn6, fn8, M, F6, F8, name8
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone import x86 as X

md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True
IMG6 = open('/home/claude/work/tu6.img', 'rb').read()
IMG8 = open('/home/claude/work/tu8.img', 'rb').read()
END6 = dict(zip(map(int, F6['starts']), map(int, F6['ends'])))
END8 = dict(zip(map(int, F8['starts']), map(int, F8['ends'])))


def tok(i, regs):
    s = i.mnemonic
    ops = []
    for op in i.operands:
        if op.type == X.X86_OP_REG:
            ops.append(i.reg_name(op.reg) if regs else 'r%d' % op.size)
        elif op.type == X.X86_OP_IMM:
            if i.group(X.X86_GRP_JUMP) or i.group(X.X86_GRP_CALL):
                ops.append('L')
            else:
                ops.append('i%x' % (op.imm & 0xffffffffffffffff))
        elif op.type == X.X86_OP_MEM:
            if op.mem.base == X.X86_REG_RIP:
                ops.append('G')
            else:
                b = i.reg_name(op.mem.base) if (regs and op.mem.base) else 'b'
                ix = i.reg_name(op.mem.index) if (regs and op.mem.index) else ('x' if op.mem.index else '')
                ops.append('[%s%s*%d+%x]' % (b, ix, op.mem.scale, op.mem.disp & 0xffffffff))
    return s + ' ' + ','.join(ops)


@functools.lru_cache(64)
def dis(which, start):
    img, ends = (IMG6, END6) if which == 6 else (IMG8, END8)
    e = ends[start]
    return list(md.disasm(img[start:e], start))


def map_addr(a6):
    """Returns dict with a8 (or None), f6, f8, idx info and whether instruction text (with regs) matches."""
    f6 = fn6(a6)
    if f6 is None:
        return {'a8': None, 'why': 'no TU6 function'}
    f8 = M.get(f6)
    if f8 is None:
        return {'a8': None, 'why': 'TU6 fn %x unmatched' % f6, 'f6': f6}
    i6 = dis(6, f6)
    i8 = dis(8, f8)
    k6 = next((k for k, i in enumerate(i6) if i.address <= a6 < i.address + i.size), None)
    if k6 is None:
        return {'a8': None, 'why': 'addr not on insn', 'f6': f6, 'f8': f8}
    t6 = [tok(i, False) for i in i6]
    t8 = [tok(i, False) for i in i8]
    sm = difflib.SequenceMatcher(None, t6, t8, autojunk=False)
    k8 = None
    for tag, a1, a2, b1, b2 in sm.get_opcodes():
        if a1 <= k6 < a2:
            if tag == 'equal' or (tag == 'replace' and a2 - a1 == b2 - b1):
                k8 = b1 + (k6 - a1)
                exact = tag == 'equal'
            break
    if k8 is None:
        return {'a8': None, 'why': 'insn in changed block', 'f6': f6, 'f8': f8, 'ratio': sm.ratio()}
    a8 = i8[k8].address + (a6 - i6[k6].address)
    return {'a8': a8, 'f6': f6, 'f8': f8, 'k6': k6, 'k8': k8, 'exact': exact, 'ratio': sm.ratio(),
            'i6': i6, 'i8': i8, 'name8': name8(f8)}


def window_compare(a6, a8, nbytes=48, i6=None, i8=None):
    """Compare instruction text WITH registers over a window after a6/a8. Returns list of (t6,t8) and same flag."""
    c6 = list(md.disasm(IMG6[a6:a6 + nbytes + 15], a6))
    c8 = list(md.disasm(IMG8[a8:a8 + nbytes + 15], a8))
    out = []
    n = 0
    for x, y in zip(c6, c8):
        out.append((x.address, tok(x, True), y.address, tok(y, True), x.size, y.size))
        n += x.size
        if n >= nbytes:
            break
    same = all(p[1] == p[3] for p in out)
    return out, same
