"""Per-function features for TU6/TU8 matching."""
import struct, sys, hashlib, numpy as np, pickle
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone import x86 as X

md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True


def pdata(img, secs_pdata):
    va, size = secs_pdata
    raw = np.frombuffer(img[va:va + size // 12 * 12], dtype='<u4').reshape(-1, 3)
    return raw  # begin, end, unwind


def fn_map(img, pdata_va, pdata_size):
    p = pdata(img, (pdata_va, pdata_size))
    starts = p[:, 0].astype(np.int64)
    ends = p[:, 1].astype(np.int64)
    o = np.argsort(starts)
    return starts[o], ends[o]


def norm_ins(i):
    """mnemonic + operands with relative/rip/large-immediate values masked."""
    s = i.mnemonic
    ops = []
    for op in i.operands:
        if op.type == X.X86_OP_REG:
            ops.append('r%d' % op.size)
        elif op.type == X.X86_OP_IMM:
            if i.group(X.X86_GRP_JUMP) or i.group(X.X86_GRP_CALL):
                ops.append('L')
            else:
                v = op.imm & 0xffffffffffffffff
                ops.append('i%x' % v if v < 0x10000 else 'I')
        elif op.type == X.X86_OP_MEM:
            if op.mem.base == X.X86_REG_RIP:
                ops.append('G')
            else:
                ops.append('m%x' % (op.mem.disp & 0xffffffff))
    return s + ' ' + ','.join(ops)


def features(img, start, end, maxins=4000):
    code = img[start:end]
    toks = []
    calls = 0
    for i in md.disasm(code, start):
        toks.append(norm_ins(i))
        if i.mnemonic == 'call':
            calls += 1
        if len(toks) >= maxins:
            break
    return toks


def tok_hash(toks):
    return hashlib.blake2b('\n'.join(toks).encode(), digest_size=8).hexdigest()
