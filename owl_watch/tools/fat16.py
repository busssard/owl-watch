"""Adds files to the FAT16 of the storage chip, as a plan: which blocks would change, from what to what. Nothing is written here, linux/buecher does that.

The rules, and check() makes sure of them in the finished plan before anybody gets it:
  1. Only clusters that are free in both tables get data. In the tables only numbers that were 0 change
  2. In a folder that is there already only free places get an entry. No entry, no file and no folder is changed, moved or deleted
  3. New things only below OWL. If OWL is missing, one free place of the root folder gets it
  4. No plan at all when the file system is not clean: two different tables, broken or crossed chains, wrong sizes, marks of a hard switch off
  5. The order of writing: data, second table, first table, and the entries at the very end. Whatever is interrupted before the last step cannot be
     seen by anybody, the old state is still whole. At worst some clusters stay marked as used

Blocks are 512 bytes, counted from the beginning of the chip."""
import struct, time

END = 0xFFFF


class Unclean(Exception):
    pass


class Volume:
    def __init__(self, read, blocks, ours={}):
        """read(block, number) gives the bytes. Reads the partition table, both tables and all folders. ours: {cluster: number} of a writing that was interrupted. These
        may stand in one or both tables already, and are taken as free if nothing else is connected with them"""
        self.read, self.blocks = read, blocks; m = read(0, 1)
        if m[510:512] != b'\x55\xaa': raise Unclean('Block 0 is no partition table.')
        parts = [(m[446 + 16 * i + 4], *struct.unpack_from('<II', m, 446 + 16 * i + 8)) for i in range(4)]; parts = [p for p in parts if p[0]]
        if len(parts) != 1 or parts[0][0] not in (4, 6, 14): raise Unclean(f'One partition with FAT16 was expected, not {parts}.')
        _, self.at, n = parts[0]; b = self.boot = read(self.at, 1)
        bps, self.spc, self.res, self.nfat, self.root, small, _, self.spf = struct.unpack_from('<HBHBHHBH', b, 11); total = small or struct.unpack_from('<I', b, 32)[0]
        if b[510:512] != b'\x55\xaa' or bps != 512 or self.nfat != 2 or not self.spc or self.spc & self.spc - 1 or not self.res or not self.spf or not self.root or self.root % 16: raise Unclean('The file system is of an unknown kind.')
        if total > n or self.at + n > blocks: raise Unclean('The file system is larger than its partition or the chip.')
        self.fat1, self.dir0 = self.at + self.res, self.at + self.res + 2 * self.spf; self.data = self.dir0 + self.root // 16; self.count = (self.at + total - self.data) // self.spc
        if not 4085 <= self.count <= 65524 or self.count + 2 > self.spf * 256: raise Unclean('The number of clusters does not fit to FAT16.')
        self.tables = [read(self.fat1 + i * self.spf, self.spf) for i in (0, 1)]
        if ours: self.tables = [self._without(t, ours) for t in self.tables]
        if self.tables[0] != self.tables[1]: raise Unclean('The two tables of the file system are different.')
        self.fat = list(struct.unpack(f'<{self.spf * 256}H', self.tables[0]))
        if self.fat[0] != 0xFF00 | b[21] or self.fat[1] < 0xFFF8: raise Unclean(f'The file system was not closed properly (marks {self.fat[0]:04x} {self.fat[1]:04x}).')
        self.owner, self.files, self.lost = {}, {}, 0; self.folders = {(): [self.dir0 + i for i in range(self.root // 16)]}; self.first = {(): 0}
        self._tree(()); used = {c for c in range(2, self.count + 2) if self.fat[c] and self.fat[c] != 0xFFF7}; self.lost = len(used - set(self.owner))
        self.free = [c for c in range(2, self.count + 2) if not self.fat[c]]

    def _without(self, t, ours):
        t = bytearray(t)
        for c, v in ours.items():
            x = struct.unpack_from('<H', t, 2 * c)[0]
            if x not in (0, v): raise Unclean('The unfinished writing does not fit to this chip any more.')
            struct.pack_into('<H', t, 2 * c, 0)
        return bytes(t)
    def lba(self, c): return self.data + (c - 2) * self.spc
    def chain(self, c, who):
        out = []
        while True:
            if not 2 <= c < self.count + 2: raise Unclean(f'{who} leads out of the file system.')
            if c in self.owner: raise Unclean(f'{who} and {self.owner[c]} share a part.')
            if not self.fat[c] or self.fat[c] == 0xFFF7: raise Unclean(f'{who} has a part that is marked as free or damaged.')
            self.owner[c] = who; out.append(c)
            if self.fat[c] >= 0xFFF8: return out
            c = self.fat[c]
    def entries(self, folder):
        """(block, place in it, the 32 bytes) of every place, also free ones"""
        runs = []
        for q in self.folders[folder]:
            if runs and q == runs[-1][0] + runs[-1][1]: runs[-1][1] += 1
            else: runs.append([q, 1])
        for a, n in runs:
            b = self.read(a, n)
            for o in range(0, n * 512, 32): yield a + o // 512, o % 512, b[o:o + 32]
    def _tree(self, path):
        done, sub = False, []
        for q, o, e in self.entries(path):
            if e[0] == 0: done = True
            if done and e[0]: raise Unclean(f'The folder /{"/".join(path)} has entries behind its end.')
            if done or e[0] == 0xE5 or e[11] & 0x3F == 15 or e[11] & 8 or e[0] == 0x2E: continue
            name = short(e); who = '/' + '/'.join(path + (name,)); c, size = struct.unpack_from('<HI', e, 26)
            if e[11] & 0x10:
                if len(path) > 20: raise Unclean(f'{who} is nested too deeply.')
                self.folders[path + (name,)] = [self.lba(x) + i for x in self.chain(c, who) for i in range(self.spc)]; self.first[path + (name,)] = c; sub.append(path + (name,)); continue
            parts = self.chain(c, who) if c else []
            if not (len(parts) - 1) * self.spc * 512 < size <= len(parts) * self.spc * 512 and (size or parts): raise Unclean(f'{who} has {size} bytes in {len(parts)} parts, that does not fit.')
            self.files[path + (name,)] = size, parts, struct.unpack_from('<HH', e, 22)
        for p in sub: self._tree(p)
    def content(self, path): size, parts, _ = self.files[path]; return b''.join(self.read(self.lba(c), self.spc) for c in parts)[:size]


def short(e):
    a, b = e[:8].decode('latin-1').rstrip(), e[8:11].decode('latin-1').rstrip(); return a + ('.' + b if b else '')
def entry(name, attr, first, size, when):
    a, _, b = name.partition('.')
    if not 1 <= len(a) <= 8 or len(b) > 3 or not all(c.isascii() and (c.isupper() or c.isdigit()) for c in a + b): raise ValueError(f'{name} is no short name')
    t = time.localtime(when); d, h = (t.tm_year - 1980) << 9 | t.tm_mon << 5 | t.tm_mday, t.tm_hour << 11 | t.tm_min << 5 | min(t.tm_sec, 59) // 2
    return a.ljust(8).encode() + b.ljust(3).encode() + struct.pack('<BBBHHHHHHHI', attr, 0, 0, h, d, d, 0, h, d, first, size)


class Plan:
    """files: {('OWL', 'HOEREN', 'LISTE.BIN'): bytes or a function that gives them}, in the order in which they shall appear. sizes: the lengths where a function is given"""
    def __init__(self, vol, files, when=None, sizes={}):
        self.vol, self.new = vol, dict(files); when = time.time() if when is None else when; self.size = {p: sizes[p] if callable(d) else len(d) for p, d in files.items()}
        for p in files:
            if p[0] != 'OWL' or len(p) < 2: raise ValueError(f'/{"/".join(p)} is not below OWL')
            if p in vol.files or p in vol.folders: raise ValueError(f'/{"/".join(p)} is there already')
        free = iter(self._order(vol)); part = vol.spc * 512; self.where, self.fat, inside, made = {}, {}, {}, []
        def take(n):
            c = []
            for _ in range(n):
                try: c.append(next(free))
                except StopIteration: raise ValueError(f'Not enough space: {sum(self.size.values()) / 1e6:.1f} MB are needed, {len(vol.free) * part / 1e6:.1f} MB are free.') from None
            for a, b in zip(c, c[1:] + [END]): self.fat[a] = b
            return c
        for p in files:
            for i in range(1, len(p)):
                f = p[:i]
                if f in vol.files: raise ValueError(f'/{"/".join(f)} is a file, not a folder')
                if f not in vol.folders and f not in inside: inside[f] = []; made.append(f)
        for p in files: self.where[p] = take((self.size[p] + part - 1) // part)
        for f in made: self.where[f] = take(1)
        first = lambda p: self.where[p][0] if self.where.get(p) else vol.first.get(p, 0)
        hooks = {}                                                          # entries for folders that are there already
        for p in made + list(files):
            e = entry(p[-1], 0x10 if p in inside else 0x20, first(p), 0 if p in inside else self.size[p], when); (inside if p[:-1] in inside else hooks).setdefault(p[:-1], []).append(e)
        self.folder = {}
        for f in made:
            d = entry('X', 0x10, first(f), 0, when), entry('X', 0x10, first(f[:-1]), 0, when); d = b'.          ' + d[0][11:] + b'..         ' + d[1][11:] + b''.join(inside[f])
            if len(d) > part - 32: raise ValueError(f'Too many files for the folder /{"/".join(f)}')
            self.folder[f] = d.ljust(part, b'\0')
        self.hooks = []                                                     # (block, before, after), the last one makes everything visible
        for f, new in hooks.items():
            blocks, places = {}, [(q, o, e) for q, o, e in vol.entries(f)]; end = next((i for i, (_, _, e) in enumerate(places) if not e[0]), len(places)); spots = places[end:end + len(new)]
            if len(spots) < len(new): spots = [x for x in places if x[2][0] == 0xE5][:len(new)]          # the end is reached: places of deleted files
            if len(spots) < len(new): raise ValueError(f'The folder /{"/".join(f)} has no room for {len(new)} more entries.')
            for (q, o, _), e in zip(spots, new): b = blocks.setdefault(q, [vol.read(q, 1), None]); b[1] = (b[1] or b[0])[:o] + e + (b[1] or b[0])[o + 32:]
            self.hooks += [(q, *blocks[q]) for q in sorted(blocks)]
        a = bytearray(vol.tables[0])
        for c, v in self.fat.items(): struct.pack_into('<H', a, 2 * c, v)
        self.table = bytes(a); self.sectors = [i for i in range(vol.spf) if vol.tables[0][i * 512:i * 512 + 512] != self.table[i * 512:i * 512 + 512]]; self.check()

    @staticmethod
    def _order(vol):
        """free clusters, the longest gap first: files in one piece are read more quickly"""
        runs = []
        for c in vol.free:
            if runs and runs[-1][-1] == c - 1: runs[-1].append(c)
            else: runs.append([c])
        return [c for r in sorted(runs, key=lambda r: -len(r)) for c in r]

    def check(self):
        v, free = self.vol, set(self.vol.free); used = [c for p in self.where.values() for c in p]
        assert len(used) == len(set(used)) and set(used) <= free and set(used) == set(self.fat), 'rule 1: clusters'
        for t in v.tables:
            for a, b in zip(struct.iter_unpack('<H', t), struct.iter_unpack('<H', self.table)): assert a == b or a[0] == 0 and (b[0] == END or b[0] in set_(self, used)), 'rule 1: tables'
        for q, old, new in self.hooks:
            assert v.dir0 <= q < v.data or any(q in b and f[0] == 'OWL' for f, b in v.folders.items() if f), 'rule 3'
            for o in range(0, 512, 32): assert old[o:o + 32] == new[o:o + 32] or old[o] in (0, 0xE5), 'rule 2'
        roots = [new[o:o + 11] for q, old, new in self.hooks if q < v.data for o in range(0, 512, 32) if old[o:o + 32] != new[o:o + 32]]; assert roots in ([], [b'OWL        ']), 'rule 3: root'

    def data(self):
        """yields (block, bytes) of all new clusters, in the order of the chip as far as possible. Whole clusters, so that nothing old is left behind the end of a file"""
        part = self.vol.spc * 512
        for p, parts in self.where.items():
            d = self.folder.get(p) or (self.new[p]() if callable(self.new[p]) else self.new[p])
            if p not in self.folder and len(d) != self.size[p]: raise ValueError(f'/{"/".join(p)} has changed while it was read')
            for i, c in enumerate(parts): yield self.vol.lba(c), d[i * part:i * part + part].ljust(part, b'\0')
    def tables(self):
        """(block, before, after): the second table first"""
        v = self.vol
        for k in (1, 0):
            for i in self.sectors: yield v.fat1 + k * v.spf + i, v.tables[k][i * 512:i * 512 + 512], self.table[i * 512:i * 512 + 512]
    def bytes(self): return sum(len(p) for p in self.where.values()) * self.vol.spc * 512


def set_(plan, used):
    if not hasattr(plan, '_used'): plan._used = set(used)
    return plan._used


# ---------- a chip in a file, for tests
class File:
    def __init__(self, path, write=False): self.f = open(path, 'r+b' if write else 'rb'); self.f.seek(0, 2); self.blocks = self.f.tell() // 512
    def read(self, q, n=1): self.f.seek(q * 512); return self.f.read(n * 512)
    def write(self, q, d): self.f.seek(q * 512); self.f.write(d)
    def close(self): self.f.close()


def blank(path, blocks=983040, at=496, spc=16, spf=240, root=512, res=8):
    """an empty chip with the same numbers as the one of the A23"""
    n = blocks - at - 1024; m = bytearray(512); struct.pack_into('<BBBBBBBBII', m, 446, 0x80, 0, 1, 0, 6, 0xFE, 0xFF, 0xFF, at, n); m[510:] = b'\x55\xaa'
    b = bytearray(512); b[:11] = b'\xEB\x3C\x90MSDOS5.0'; struct.pack_into('<HBHBHHBHHHIIBBBI', b, 11, 512, spc, res, 2, root, 0, 0xF8, spf, 63, 255, at, n, 0x80, 0, 0x29, 0x12345678); b[43:62] = b'TEST       FAT16   '; b[510:] = b'\x55\xaa'
    with open(path, 'wb') as f:
        f.truncate(blocks * 512); f.write(m); f.seek(at * 512); f.write(b)
        for i in (0, 1): f.seek((at + res + i * spf) * 512); f.write(b'\xF8\xFF\xFF\xFF')


def carry_out(plan, write):
    """all steps in their order, for a chip in a file"""
    for q, d in plan.data(): write(q, d)
    for q, _, new in list(plan.tables()) + plan.hooks: write(q, new)
