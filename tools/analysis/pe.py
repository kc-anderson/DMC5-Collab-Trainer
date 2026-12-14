import re, struct, functools

class PE:
    def __init__(self, path):
        self.data = open(path, 'rb').read()
        d = self.data
        pe = struct.unpack_from('<I', d, 0x3c)[0]
        nsec = struct.unpack_from('<H', d, pe + 6)[0]
        opt = struct.unpack_from('<H', d, pe + 20)[0]
        self.imagebase = struct.unpack_from('<Q', d, pe + 24 + 24)[0]
        self.secs = []
        o = pe + 24 + opt
        for _ in range(nsec):
            name = d[o:o + 8].rstrip(b'\0').decode()
            vs, va, rs, ra = struct.unpack_from('<IIII', d, o + 8)
            self.secs.append((name, va, vs, ra, rs))
            o += 40
        # build a flat virtual image (only mapped sections)
        size = max(va + max(vs, rs) for _, va, vs, _, rs in self.secs)
        img = bytearray(size)
        img[:0x1000] = d[:0x1000]
        for _, va, vs, ra, rs in self.secs:
            n = min(vs, rs) if vs else rs
            img[va:va + n] = d[ra:ra + n]
        self.img = bytes(img)
        self.text = next(s for s in self.secs if s[0] == '.text')

    def sec_of(self, rva):
        for s in self.secs:
            if s[1] <= rva < s[1] + max(s[2], s[4]):
                return s[0]

    def read(self, rva, n):
        return self.img[rva:rva + n]


def build_pattern(p):
    s = ''.join(p.split())
    out = []
    i = 0
    while i < len(s):
        if s[i] != '?':
            if i + 1 >= len(s):
                break
            out.append(int(s[i:i+2], 16)); i += 2
        else:
            out.append(-1); i += 1
    return out


def pat_to_re(p):
    out = b''
    for b in (build_pattern(p) if isinstance(p, str) else p):
        out += b'.' if b < 0 else re.escape(bytes([b]))
    return re.compile(out, re.S)


def scan(img, p, start=0, end=None, limit=5):
    r = pat_to_re(p)
    res = []
    for m in r.finditer(img, start, end if end else len(img)):
        res.append(m.start())
        if len(res) >= limit:
            break
    return res


@functools.lru_cache(None)
def load_img(path='/home/claude/work/tu8.img'):
    return open(path, 'rb').read()
