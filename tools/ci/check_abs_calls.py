"""Fail if sssiyan.dll's .text uses absolute 32-bit addresses: call/jmp through [abs32] (ff 14 25 / ff 24 25), or any
other memory operand with no base, no index and no segment override (e.g. `mulss xmm1, [abs32]`).

Recent clang-cl encodes MS-asm `call qword ptr [SomeFunction]` (a *function* symbol) as `call [abs32]`, which reads
8 bytes of code as a pointer through a truncated address and crashes the moment the detour runs. The 1.23ca release
DLL (older clang) had zero such instructions. In naked detours, write `call SomeFunction` for functions and
`call qword ptr [someVariable]` only for variables that hold an address.
Data operands in naked asm (`cmp byte ptr [Mod::cheaton], 1`) are RIP-relative today; the second check makes sure a
toolchain change can't silently turn them absolute. gs:/fs: (TLS) operands and 64-bit movabs moffs are excluded.
usage: python check_abs_calls.py path/to/sssiyan.dll
"""
import re, sys
import pefile

pe = pefile.PE(sys.argv[1])
text = next(s for s in pe.sections if s.Name.rstrip(b'\0') == b'.text')
data = text.get_data()
hits = [m.start() + text.VirtualAddress for m in re.finditer(rb'\xff[\x14\x24]\x25', data)]
if hits:
    print(f'{len(hits)} absolute-address call/jmp candidates in .text, first RVAs:', ', '.join(hex(h) for h in hits[:20]))
    sys.exit(1)
print('no absolute-address call/jmp in .text')

try:
    from capstone import Cs, CS_ARCH_X86, CS_MODE_64
    from capstone.x86 import X86_OP_MEM, X86_REG_INVALID
except ImportError:
    print('capstone not installed; skipping the absolute data operand check')
    sys.exit(0)
md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True
md.skipdata = True
bad = []
# Linear sweep over .text (data in .text may decode as noise; movabs is skipped for that reason too).
for i in md.disasm(data, text.VirtualAddress):
    if i.id == 0 or i.mnemonic == 'movabs':
        continue
    for op in i.operands:
        if (op.type == X86_OP_MEM and op.mem.base == X86_REG_INVALID and op.mem.index == X86_REG_INVALID
                and op.mem.segment == X86_REG_INVALID):
            bad.append(f'{i.address:#x}: {i.mnemonic} {i.op_str}')
if bad:
    print(f'{len(bad)} absolute [disp32] memory operands in .text:')
    print('\n'.join(bad[:20]))
    sys.exit(1)
print('no absolute [disp32] memory operands in .text')
