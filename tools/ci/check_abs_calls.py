"""Fail if sssiyan.dll contains call/jmp through an absolute 32-bit address (ff 14 25 / ff 24 25 in .text).

Recent clang-cl encodes MS-asm `call qword ptr [SomeFunction]` (a *function* symbol) as `call [abs32]`, which reads
8 bytes of code as a pointer through a truncated address and crashes the moment the detour runs. The 1.23ca release
DLL (older clang) had zero such instructions. In naked detours, write `call SomeFunction` for functions and
`call qword ptr [someVariable]` only for variables that hold an address.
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
