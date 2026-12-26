# SPDX-License-Identifier: GPL-3.0-or-later
"""The storage chip for machine.py: the original's own file system runs unchanged on a copy of the chip that the owner has made (linux/bilder writes it, chip.img).
Replaced are only the functions of its driver, that is the talk with the chip itself. The copy is never changed: what is written stays in a list here."""
import mmap, struct

DRIVER = dict(mount=0x102CCD6C, shut=0x102CCEE0, read=0x102CCDCC, write=0x102CCEE4, change=0x102CC740, discard=0x102CC628, geometry=0x102CC668, resume=0x100976F0, ioctl=0x102CCE14)     # from the table 0xF008A420


class Chip:
    def __init__(s, w, path):
        """fail: None, or a function (first block, how many) that gives an error number instead of the data. log: what was read"""
        s.w, f = w, open(path, 'rb'); s.img = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ); s.blocks = len(s.img) // 512; s.new, s.log, s.fail, s.gone = {}, [], None, False
        for n, a in DRIVER.items(): w.stub(a, lambda m, n=n: getattr(s, n)(*[m.arg(i) for i in range(4)]))
    def block(s, i): return s.new.get(i) or s.img[i * 512:i * 512 + 512]
    def mount(s, *a): return -101 if s.gone else 512
    def shut(s, *a): return 0
    def read(s, d, first, n, to):
        if s.gone: return -101
        if s.fail and (e := s.fail(first, n)): return e
        s.log.append((s.w.ticks, first, n, to)); s.w.uc.mem_write(to, b''.join(s.block(first + i) for i in range(n))); return 0
    def write(s, d, first, n, at):
        if s.gone: return -101
        for i in range(n): s.new[first + i] = s.w.rd(at + 512 * i, 512)
        return 0
    def change(s, *a): return -101 if s.gone else 0
    def discard(s, *a): return 0
    def geometry(s, d, g, m, _):
        if s.gone: return -101
        s.w.uc.mem_write(g, bytes(12) + struct.pack('<I', s.blocks)); s.w.uc.mem_write(m, b'\xF8'); return 0
    def resume(s, *a): return 0
    def ioctl(s, d, what, p, _):
        if s.gone: return -57
        if what == 3: s.w.w32(p, s.w.r32(p) | 0x10); s.w.w32(p + 4, s.blocks); s.w.uc.mem_write(p + 8, b'\0\0')
        return 0

    def find(s, path):
        """the blocks of a file and its entry in the folder, by our own look at the FAT16: to test what the original has read"""
        rd = lambda i, n=1: b''.join(s.block(i + k) for k in range(n)); p = struct.unpack_from('<I', rd(0), 454)[0]; b = rd(p)
        spc, res, nf, root, fat = b[13], *struct.unpack_from('<H', b, 14), b[16], *struct.unpack_from('<H', b, 17), *struct.unpack_from('<H', b, 22)
        at = p + res + nf * fat; data = at + (root * 32 + 511) // 512; lba = lambda c: data + (c - 2) * spc; blocks = list(range(at, data))
        for part in path.split('\\'):
            long, hit = '', None
            for q in blocks:
                for o in range(0, 512, 32):
                    e = rd(q)[o:o + 32]
                    if e[0] in (0, 0xE5): long = ''; continue
                    if e[11] == 15: long = (e[1:11] + e[14:26] + e[28:32]).decode('utf-16le', 'replace').split('\0')[0].rstrip('￿') + long; continue
                    short = e[:8].decode('latin-1').strip() + ('.' + e[8:11].decode('latin-1').strip() if e[8:11].strip() else '')
                    if part.lower() in (long.lower(), short.lower()) and hit is None: hit = (q, o, e)
                    long = ''
            if not hit: raise FileNotFoundError(path)
            c, blocks = struct.unpack_from('<H', hit[2], 26)[0], []
            while 2 <= c < 0xFFF0: blocks += range(lba(c), lba(c) + spc); c = struct.unpack_from('<H', rd(p + res + c // 256), c % 256 * 2)[0]
        return blocks, hit, struct.unpack_from('<I', hit[2], 28)[0]
    def spoil(s, q, change):
        """another content for block q: change(bytearray)"""
        b = bytearray(s.block(q)); change(b); s.new[q] = bytes(b)
