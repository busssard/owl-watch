#!/usr/bin/env python3
"""Tests of owl-link without a watch:  python3 tools/test_owl_link.py

Two stand ins. FatImage is a FAT16 image of the same size and layout as the storage chip (983040 blocks, one partition from block 496 on),
read and written by the small code in this file, no root and no mount. A plain folder plays the mounted drive for the whole program, with
invented /sys, mount table and fake programs (udisksctl, notify-send, zenity, systemctl) in temporary folders. Names, sounds and
vendor folders are invented. Not covered: the FAT driver of Linux, udisks itself and the real watch.
With FFMPEG=/path/to/ffmpeg, or ffmpeg installed, one test also runs the real tools/hoerbuch.py."""
import contextlib, errno, hashlib, importlib.machinery, importlib.util, io, json, os, pty, random, shutil, signal, socket, struct, subprocess, sys, tempfile, time, unicodedata, unittest, wave
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.realpath(__file__))


def load(path):
    spec = importlib.util.spec_from_loader('owl_link', importlib.machinery.SourceFileLoader('owl_link', path))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def noise(tag, n): return hashlib.shake_128(b'owl link test ' + str(tag).encode()).digest(n)


VENDOR = {'JH_Y36T47/Rec/bild01.bmp': 40000, 'JH_WG/Spiel eins/figur.gif': 9000, 'zmaee/000157c3/000157c3.app': 123456, 'Photos/IMG0001.JPG': 31000,
          'Töne/Klingel für früh.mp3': 70000, 'leer.txt': 0, 'owlish.dat': 5000}

FAKE_HOERBUCH = r'''
import json, os, sys, zlib
a = sys.argv[1:]; ziel = a[a.index('--ziel') + 1]; q = a[0] if a[0] != '--ziel' else None
open(os.path.join(ziel, '.gitignore'), 'w').write('*')
open(os.environ['FAKE_LOG'], 'a').write('hoerbuch ' + str(q) + '\n')
if q:
    if 'kaputt' in q: print('Das Buch ist kaputt.'); sys.exit(1)
    t = os.path.splitext(os.path.basename(q))[0]; d = os.path.join(ziel, 'B%07X' % (zlib.crc32(t.encode()) >> 4)); os.mkdir(d)
    fs = [q] if os.path.isfile(q) else sorted(os.path.join(p, f) for p, _, n in os.walk(q) for f in n if f.endswith('.mp3'))
    for i, f in enumerate(fs): open(os.path.join(d, '%03d.MP3' % (i + 1)), 'wb').write(open(f, 'rb').read())
    json.dump({'titel': t}, open(os.path.join(d, 'BUCH.TXT'), 'w'))
books = [json.load(open(os.path.join(ziel, d, 'BUCH.TXT')))['titel'] for d in sorted(os.listdir(ziel)) if os.path.exists(os.path.join(ziel, d, 'BUCH.TXT'))]
open(os.path.join(ziel, 'LISTE.BIN'), 'w').write('OWLH' + json.dumps(sorted(books)))
'''

FAKE_TOOL = r'''#!PYTHON
import json, os, sys
name, a, w = os.path.basename(sys.argv[0]), sys.argv[1:], os.environ['FAKE_WORLD']
open(os.environ['FAKE_LOG'], 'a').write(name + ' ' + json.dumps(a, ensure_ascii=False) + '\n')
cfg = json.load(open(os.path.join(w, 'fake.json')))
if name == 'udisksctl':
    dev = a[a.index('-b') + 1]; lines = open(os.path.join(w, 'mountinfo')).read().splitlines(True)
    if a[0] == 'mount' and dev in cfg['mounts']: lines.append(cfg['mounts'][dev].replace(' rw,', ' ro,', 1) if 'ro' in a else cfg['mounts'][dev])
    elif a[0] == 'unmount' and not cfg.get('busy'): lines = [l for l in lines if ' ' + dev + ' ' not in l]
    else: sys.exit(1)
    open(os.path.join(w, 'mountinfo'), 'w').writelines(lines)
if name == 'zenity':
    v = cfg['zenity'].pop(0) if cfg['zenity'] else None
    json.dump(cfg, open(os.path.join(w, 'fake.json'), 'w'))
    if v is None: sys.exit(1)
    print(v)
'''


# ---------- a FAT16 image ----------

class FatImage:
    BLOCKS, START, SIZE, PER, ROOT = 983040, 496, 981520, 16, 512

    def __init__(self, path):
        self.f = open(path, 'w+b', buffering=0)
        self.f.truncate(self.BLOCKS * 512)
        self.left = None                                        # sector writes until somebody pulls the cable
        self.fatlen = -(-(self.SIZE // self.PER + 2) * 2 // 512)
        self.fat0, self.root0 = self.START + 1, self.START + 1 + 2 * self.fatlen
        self.data0 = self.root0 + self.ROOT * 32 // 512
        self.count = (self.SIZE - (self.data0 - self.START)) // self.PER
        self.put(0, b'\0' * 446 + struct.pack('<B3sB3sII', 0x80, b'\1\1\0', 6, b'\xfe\xff\xff', self.START, self.SIZE) + b'\0' * 48 + b'\x55\xaa')
        b = struct.pack('<3s8sHBHBHHBHHHIIBBBI11s8s', b'\xeb\x3c\x90', b'INVENTED', 512, self.PER, 1, 2, self.ROOT, 0, 0xF8, self.fatlen, 63, 255,
                        self.START, self.SIZE, 0x80, 0, 0x29, 0x12345678, b'NO NAME    ', b'FAT16   ')
        self.put(self.START, b.ljust(510, b'\0') + b'\x55\xaa')
        self.fat = [0xFFF8, 0xFFFF] + [0] * self.count
        self.save_fat(range(2))
        self.hint = 2

    def check(self):
        if self.left is not None and self.left <= 0:
            raise OSError(errno.EIO, 'Input/output error')

    def put(self, sector, data):
        for i in range(0, len(data), 512):
            self.check()
            if self.left is not None:
                self.left -= 1
            self.f.seek((sector + i // 512) * 512)
            self.f.write(data[i:i + 512])

    def get(self, sector, n):
        self.check()
        self.f.seek(sector * 512)
        return self.f.read(n * 512)

    def save_fat(self, clusters):
        for s in sorted({c // 256 for c in clusters}):
            row = struct.pack('<256H', *(self.fat[s * 256:s * 256 + 256] + [0] * 256)[:256])
            for copy in range(2):
                self.put(self.fat0 + copy * self.fatlen + s, row)

    def chain(self, c):
        out = []
        while 2 <= c < 0xFFF0:
            out.append(c)
            c = self.fat[c]
        return out

    def alloc(self, n):
        got, c = [], self.hint
        for _ in range(self.count):
            if len(got) == n:
                break
            if c >= self.count + 2:
                c = 2
            if not self.fat[c]:
                got.append(c)
            c += 1
        if len(got) < n:
            raise OSError(errno.ENOSPC, 'No space left on device')
        self.hint = c
        for a, b in zip(got, got[1:] + [0xFFFF]):
            self.fat[a] = b
        self.save_fat(got)
        return got

    def drop(self, first):
        c = self.chain(first)
        for x in c:
            self.fat[x] = 0
        self.save_fat(c)

    def sectors(self, folder):
        """folder: first cluster, 0 is the root"""
        if not folder:
            return list(range(self.root0, self.data0))
        return [self.data0 + (c - 2) * self.PER + i for c in self.chain(folder) for i in range(self.PER)]

    def entries(self, folder):
        """[(name, attributes, first cluster, size, raw bytes, place of the first piece, pieces)]"""
        raw, out, long, begin = b''.join(self.get(s, 1) for s in self.sectors(folder)), [], [], 0
        for i in range(0, len(raw), 32):
            e = raw[i:i + 32]
            if e[0] == 0:
                break
            if e[0] in (0xE5, 0x2E):                            # removed, or the entries . and ..
                long = []
                continue
            if e[11] == 15:
                if e[0] & 64:                                   # the first piece of a name. Pieces without it are the rest of a torn write
                    long, begin = [], i
                long.append((e[1:11] + e[14:26] + e[28:32]))
                continue
            first = begin if long else i
            name = b''.join(reversed(long)).decode('utf-16le').split('\0')[0] if long else (e[:8].decode('cp437').rstrip() + '.' + e[8:11].decode('cp437').rstrip()).rstrip('.')
            out.append((name, e[11], struct.unpack_from('<H', e, 26)[0], struct.unpack_from('<I', e, 28)[0], raw[first:i + 32], first // 32, (i - first) // 32 + 1))
            long = []
        return out

    def poke(self, folder, place, data):
        """writes entries, sector by sector as a real driver does"""
        s = self.sectors(folder)
        for i in range(0, len(data), 32):
            n, o = divmod(place * 32 + i, 512)
            b = bytearray(self.get(s[n], 1))
            b[o:o + 32] = data[i:i + 32]
            self.put(s[n], bytes(b))

    def add(self, folder, name, attr, first, size):
        old = {e[4][-32:-21] for e in self.entries(folder)}
        n = 1
        while (short := b'%-6s' % ('OWL%03X' % (n >> 4)).encode() + b'~%X   ' % (n & 15)) in old:
            n += 1
        s = 0
        for c in short:
            s = ((s & 1) << 7 | s >> 1) + c & 255
        u = name.encode('utf-16le')
        u += b'\0\0' if len(u) % 26 else b''
        u += b'\xff' * (-len(u) % 26)
        k = len(u) // 26
        ent = b''.join(struct.pack('<B10sBBB12sH4s', i | (64 if i == k else 0), u[26 * i - 26:26 * i - 16], 15, 0, s, u[26 * i - 16:26 * i - 4], 0, u[26 * i - 4:26 * i])
                       for i in range(k, 0, -1)) + struct.pack('<11sB8xHHHHI', short, attr, 0, 0x6000, 0x5B99, first, size)
        raw = b''.join(self.get(s, 1) for s in self.sectors(folder))
        free = 0
        for i in range(len(raw) // 32):
            free = free + 1 if raw[i * 32] in (0, 0xE5) else 0
            if free == len(ent) // 32:
                return self.poke(folder, i - free + 1, ent)
        if not folder:
            raise OSError(errno.ENOSPC, 'root is full')
        new = self.alloc(1)[0]
        self.put(self.data0 + (new - 2) * self.PER, b'\0' * 512 * self.PER)
        last = self.chain(folder)[-1]
        self.fat[last] = new
        self.save_fat([last])
        self.add(folder, name, attr, first, size)

    def find(self, parts):
        """(folder, entry) or FileNotFoundError"""
        folder = 0
        for i, p in enumerate(parts):
            e = next((e for e in self.entries(folder) if e[0].casefold() == p.casefold()), None)
            if e is None:
                raise FileNotFoundError(errno.ENOENT, 'not there', p)
            if i == len(parts) - 1:
                return folder, e
            folder = e[2]

    def folder(self, parts, make=False):
        f = 0
        for i, p in enumerate(parts):
            try:
                f = self.find(parts[:i + 1])[1][2]
            except FileNotFoundError:
                if not make:
                    raise
                new = self.alloc(1)[0]
                dots = b''.join(struct.pack('<11sB8xHHHHI', n, 16, 0, 0x6000, 0x5B99, c, 0) for n, c in ((b'.          ', new), (b'..         ', f)))
                self.put(self.data0 + (new - 2) * self.PER, dots.ljust(512 * self.PER, b'\0'))
                self.add(f, p, 16, new, 0)
                f = new
        return f

    def write(self, parts, chunks, sparse=0):
        folder, first, size, last, rest = self.folder(parts[:-1], True), 0, sparse, 0, b''
        if sparse:
            first = self.alloc(-(-sparse // (512 * self.PER)))[0]
        else:
            def step(data):
                nonlocal first, last
                new = self.alloc(1)[0]
                self.put(self.data0 + (new - 2) * self.PER, data)
                if last:
                    self.fat[last] = new
                    self.save_fat([last])
                first, last = first or new, new
            try:
                for c in chunks:
                    rest, size = rest + c, size + len(c)
                    while len(rest) >= 512 * self.PER:
                        step(rest[:512 * self.PER])
                        rest = rest[512 * self.PER:]
                if rest:
                    step(rest)
                rest = b''
            finally:                                            # like Linux: a half written file has a name already
                self.add(folder, parts[-1], 32, first, size - len(rest))
            return
        self.add(folder, parts[-1], 32, first, size)

    def read(self, e): return b''.join(self.get(self.data0 + (c - 2) * self.PER, self.PER) for c in self.chain(e[2]))[:e[3]]

    def erase(self, folder, e):
        for i in reversed(range(e[6])):                         # the real entry first, then its long name, as fat_remove_entries() of Linux does
            self.poke(folder, e[5] + i, b'\xe5' + e[4][32 * i + 1:32 * i + 32])

    def walk(self, folder=0, path=()):
        for e in self.entries(folder):
            yield (*path, e[0]), e
            if e[1] & 16:
                yield from self.walk(e[2], (*path, e[0]))

    def outside(self):
        """everything that is not OWL, down to the raw entries and the places of the clusters"""
        out = {'blocks before the data': hashlib.sha256(self.get(0, self.fat0)).hexdigest()}
        for p, e in self.walk():
            if p[0].casefold() != 'owl':
                h = hashlib.sha256()
                for c in self.chain(e[2]) if not e[1] & 16 else ():
                    h.update(self.get(self.data0 + (c - 2) * self.PER, self.PER))
                out['/'.join(p)] = h.hexdigest(), e[4].hex(), hashlib.sha256(str(self.chain(e[2])).encode()).hexdigest()
        return out

    def inside(self): return {'/'.join(p[1:]): self.read(e) for p, e in self.walk() if p[0].casefold() == 'owl' and not e[1] & 16}

    def fsck(self):
        """(exit code, text) of fsck.fat for a copy of the partition, None if there is no such program"""
        tool = shutil.which('fsck.vfat', path='/usr/sbin:/sbin:' + os.environ['PATH'])
        if not tool:
            return None
        with tempfile.TemporaryDirectory() as d, open(f'{d}/part', 'wb') as g:
            g.truncate(self.SIZE * 512)
            for s in range(0, self.SIZE, 2048):
                b = self.get(self.START + s, 2048)[:(self.SIZE - s) * 512]
                if b.strip(b'\0'):
                    g.seek(s * 512)
                    g.write(b)
            g.flush()
            r = subprocess.run([tool, '-n', f'{d}/part'], capture_output=True, text=True)
            return r.returncode, r.stdout


def fat_drive(owl):
    class FatDrive(owl.Drive):
        """the real put(), clean(), remove() of owl-link on the image"""

        def __init__(self, image, readonly=False):
            self.i, self.readonly, self.spoil = image, readonly, False
            self.owl = next((e[0] for e in image.entries(0) if e[0].casefold() == 'owl'), 'OWL')

        def path(self, rel):
            p = rel.split('/')
            assert all(x not in ('', '.', '..') for x in p), rel
            return [self.owl, *p]

        def _open(self, rel): return io.BytesIO(self.i.read(self.i.find(self.path(rel))[1]))

        def _create(self, rel, chunks):
            self.i.write(self.path(rel), chunks)
            if self.spoil:                                      # one wrong bit in the storage chip
                e = self.i.find(self.path(rel))[1]
                b = bytearray(self.i.get(self.i.data0 + (e[2] - 2) * self.i.PER, 1))
                b[7] ^= 16
                self.i.put(self.i.data0 + (e[2] - 2) * self.i.PER, bytes(b))

        def _unlink(self, rel):
            f, e = self.i.find(self.path(rel))
            self.i.erase(f, e)
            self.i.drop(e[2])

        def _rmdir(self, rel):
            f, e = self.i.find(self.path(rel))
            if self.i.entries(e[2]):
                raise OSError(errno.ENOTEMPTY, 'not empty')
            self.i.erase(f, e)
            self.i.drop(e[2])

        def _rename(self, a, b):
            with contextlib.suppress(FileNotFoundError):
                self._unlink(b)
            to = self.i.folder(self.path(b)[:-1], True)
            f, e = self.i.find(self.path(a))
            self.i.add(to, self.path(b)[-1], e[1], e[2], e[3])
            self.i.erase(*self.i.find(self.path(a)))

        def _walk(self, parts=()):
            for p, e in self.i.walk():
                if p[0].casefold() == 'owl' and not e[1] & 16:
                    yield '/'.join(p[1:]), e[3]

        def free(self): return self.i.fat[2:].count(0) * 512 * self.i.PER, 512 * self.i.PER
        def flush(self): self.i.check()
        def close(self): pass
    return FatDrive


# ---------- the world around the program ----------

class World(unittest.TestCase):
    def setUp(self):
        self.t = os.path.realpath(tempfile.mkdtemp(prefix='owl_link_test'))
        self.addCleanup(shutil.rmtree, self.t, ignore_errors=True)
        self.home, self.w, self.log = f'{self.t}/home', f'{self.t}/world', f'{self.t}/calls.txt'
        for d in (self.home, f'{self.w}/sys/block', f'{self.t}/bin', f'{self.t}/tools mit Leerzeichen'):
            os.makedirs(d)
        self.tool = f'{self.t}/tools mit Leerzeichen/owl-link'
        shutil.copy(f'{HERE}/owl-link', self.tool)
        open(f'{self.t}/tools mit Leerzeichen/hoerbuch.py', 'w').write(FAKE_HOERBUCH)
        for n in ('udisksctl', 'notify-send', 'zenity', 'systemctl', 'gdbus'):
            with open(f'{self.t}/bin/{n}', 'w') as f:
                f.write(FAKE_TOOL.replace('PYTHON', sys.executable))
            os.chmod(f'{self.t}/bin/{n}', 0o755)
        open(f'{self.w}/mountinfo', 'w').write('22 1 259:1 / / rw,relatime shared:1 - ext4 /dev/nvme0n1p1 rw\n')
        open(self.log, 'w').close()
        self.fake(mounts={}, zenity=[])
        env = {'HOME': self.home, 'PATH': f'{self.t}/bin:/usr/bin:/bin', 'OWL_LINK_SYS': f'{self.w}/sys', 'OWL_LINK_MOUNTINFO': f'{self.w}/mountinfo',
               'FAKE_WORLD': self.w, 'FAKE_LOG': self.log, 'LANG': 'C.UTF-8', 'PYTHONDONTWRITEBYTECODE': '1'}
        old = dict(os.environ)
        self.addCleanup(lambda: (os.environ.clear(), os.environ.update(old)))
        os.environ.clear()
        os.environ.update(env)
        self.owl = load(self.tool)
        self.base, self.n = f'{self.home}/OwlWatch', 0

    def fake(self, **k):
        p = f'{self.w}/fake.json'
        cfg = {**(json.load(open(p)) if os.path.exists(p) else {}), **k}
        json.dump(cfg, open(p, 'w'))

    def calls(self): return open(self.log).read()

    def pc(self, rel, data):
        p = os.path.join(self.base, rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, 'wb').write(data)
        return p

    def library(self):
        for i in (1, 2, 3):
            self.pc(f'Hörbücher/Der Bär im Schnee/{i:02} Kapitel.mp3', noise(f'baer{i}', 60000 + i))
        self.pc('Hörbücher/Grüße vom Mond.mp3', noise('mond', 50001))
        self.pc('Musik/Lieder für früh/Süße Träume.mp3', noise('lied', 30000))
        self.pc('Musik/Einzeln.mp3', noise('einzeln', 20000))
        self.pc('Musik/Einzeln/liesmich.txt', b'no sound here')
        self.pc('Kalender/Übung.ics', b'BEGIN:VCALENDAR\r\n')
        self.pc('Inhalt/content.bin', noise('inhalt', 4000))

    def plug(self, disk='sdb', usb=('0e8d', '0002'), blocks=983040, parts=1, fs='vfat', mount=True, vendor=VENDOR, port=None):
        """a folder that plays the watch. Returns its path"""
        self.n += 1
        d = f'{self.w}/media/{disk} Ä'
        for p, n in vendor.items():
            os.makedirs(os.path.dirname(f'{d}/{p}'), exist_ok=True)
            open(f'{d}/{p}', 'wb').write(noise(p, n))
        os.makedirs(d, exist_ok=True)
        dev = f'{self.w}/sys/devices/usb3/{port or f"3-{self.n}"}'
        blk = f'{dev}/3-3:1.0/host0/block/{disk}'
        s = os.stat(d).st_dev
        files = {f'{dev}/idVendor': usb[0], f'{dev}/idProduct': usb[1], f'{dev}/busnum': 3, f'{dev}/devnum': self.n, f'{dev}/serial': 'NEVERSHOWN', f'{blk}/size': blocks}
        for i in range(1, parts + 1):
            files.update({f'{blk}/{disk}{i}/partition': i, f'{blk}/{disk}{i}/dev': f'{os.major(s)}:{os.minor(s)}'})
        for p, v in files.items():
            os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, 'w').write(f'{v}\n')
        with contextlib.suppress(FileNotFoundError):
            os.unlink(f'{self.w}/sys/block/{disk}')
        os.symlink(blk, f'{self.w}/sys/block/{disk}')
        line = f"{40 + self.n} 22 {os.major(s)}:{os.minor(s)} / {d.replace(' ', chr(92) + '040')} rw,nosuid - {fs} /dev/{disk}1 rw,utf8\n"
        self.fake(mounts={**json.load(open(f'{self.w}/fake.json'))['mounts'], f'/dev/{disk}1': line})
        if mount:
            open(f'{self.w}/mountinfo', 'a').write(line)
        return d

    def unplug(self, disk='sdb'):
        os.unlink(f'{self.w}/sys/block/{disk}')
        lines = open(f'{self.w}/mountinfo').readlines()
        open(f'{self.w}/mountinfo', 'w').writelines(l for l in lines if f'/dev/{disk}1' not in l)

    def cli(self, *a, ok=0):
        r = subprocess.run([sys.executable, self.tool, *a], capture_output=True, text=True, stdin=subprocess.DEVNULL)
        if ok is not None:
            self.assertEqual(r.returncode, ok, r.stdout + r.stderr)
        self.assertNotIn('Traceback', r.stderr)
        return r.stdout

    @staticmethod
    def snap(top, but=None):
        """sum, time and rights of everything below top, without the folder but"""
        out = {}
        for d, ds, fs in os.walk(top):
            if d == top and but:
                ds[:] = [x for x in ds if x.casefold() != but]
            for n in ds + fs:
                p = os.path.join(d, n)
                s = os.lstat(p)
                out[os.path.relpath(p, top)] = (s.st_mode, s.st_ino, 0 if n in ds else s.st_mtime_ns, hashlib.sha256(open(p, 'rb').read()).hexdigest() if os.path.isfile(p) else '')
        return out

    @staticmethod
    def audio(d): return json.loads(open(f'{d}/OWL/HOEREN/LISTE.BIN').read()[4:])


class OnFat(World):
    """the logic of owl-link on the FAT16 image"""

    def setUp(self):
        super().setUp()
        self.img = FatImage(f'{self.t}/karte.img')
        for p, n in VENDOR.items():
            self.img.write(p.split('/'), [noise(p, n)] if n else [])
        self.before, self.library_done = self.img.outside(), self.library()
        self.assertEqual(len(self.before), len(VENDOR) + 9)      # 8 folders and the blocks in front
        self.people, self.said = self.owl.People(), []
        self.people.say = self.said.append

    def sync(self, spoil=False, **k):
        d = fat_drive(self.owl)(self.img)
        d.spoil = spoil
        return self.owl.synchronise(d, self.base, self.people, self.owl.meet(d, self.base, self.people, 'Mia'), **k)

    def right(self):
        """is every wanted file on the watch, whole, and nothing half?"""
        have = self.img.inside()
        sums = {hashlib.sha256(v).hexdigest() for v in have.values()}
        for d, _, fs in os.walk(self.base):
            for f in fs:
                if 'Uhren' not in d and f != 'liesmich.txt':
                    self.assertIn(hashlib.sha256(open(f'{d}/{f}', 'rb').read()).hexdigest(), sums, f)
        self.assertNotIn(self.owl.TEMP, have)
        for k, v in json.loads(have[self.owl.LIST])['dateien'].items():
            self.assertEqual(hashlib.sha256(have[k]).hexdigest(), v['sha256'], k)
        return have

    def clean_fs(self):
        r = self.img.fsck()
        if r:
            self.assertEqual(r[0], 0, r[1])

    def test_sync_twice_and_tidy(self):
        self.assertEqual(self.sync()[0], True)
        have = self.right()
        self.assertEqual(have['uhr.txt'][:35], b'OWL-UHR\r\nversion=1\r\nname=Mia\r\nnumme')
        self.assertIn('KALENDER/Übung.ics', have)
        self.assertEqual(len(json.loads(have['HOEREN/LISTE.BIN'][4:])), 4)
        self.assertEqual(self.img.outside(), self.before)
        self.clean_fs()
        self.assertIn('Alles ist schon auf der Uhr', self.sync()[1])
        self.assertEqual(self.img.inside(), have)
        shutil.rmtree(f'{self.base}/Hörbücher/Der Bär im Schnee')
        text = self.sync()[1]
        self.assertIn('4 Dateien sind nicht mehr ausgewählt', text)
        self.assertGreaterEqual(set(self.img.inside()), set(have))
        self.assertEqual(self.img.inside()[self.owl.LIST], self.img.inside()[self.owl.SPARE])
        self.assertIn('4 Dateien gelöscht', self.sync(tidy=True)[1])
        self.assertEqual(len(self.right()), len(have) - 4)
        self.assertEqual(self.img.outside(), self.before)
        self.clean_fs()

    def test_pulled_out_anywhere(self):
        """the cable comes out after n written sectors, for many n, then the watch is plugged in again"""
        self.sync(dry=False)
        self.pc('Hörbücher/Neu und lang/1.mp3', noise('neu', 90000))
        self.pc('Kalender/Übung.ics', b'BEGIN:VCALENDAR\r\nnew\r\n' * 900)
        start = self.img.f.fileno(), list(self.img.fat), self.img.hint
        shutil.copy(f'{self.t}/karte.img', f'{self.t}/start.img')
        self.img.left = 10 ** 9
        self.sync()
        total = 10 ** 9 - self.img.left
        self.assertGreater(total, 200)
        rnd = random.Random(5)
        for turn, n in enumerate(sorted({0, 1, 2, 3, total - 1, total - 2, *rnd.sample(range(total), 25)})):
            with self.subTest(sectors=n), open(f'{self.t}/start.img', 'rb') as s:
                self.img.f.seek(0)
                self.img.left = None
                os.system(f'cp --sparse=always "{self.t}/start.img" "{self.t}/lauf.img"')
                self.img.f.close()
                self.img.f = open(f'{self.t}/lauf.img', 'r+b', buffering=0)
                self.img.fat, self.img.hint, self.img.left = list(start[1]), start[2], n
                with self.assertRaises(OSError):
                    self.sync()
                self.img.left = None
                raw = self.img.get(self.img.fat0, self.img.fatlen)
                self.img.fat = list(struct.unpack(f'<{len(raw) // 2}H', raw))[:self.img.count + 2]       # what really is on the chip
                self.assertEqual(self.img.outside(), self.before)
                if turn % 2:                                    # it was the wrong book: nothing of it stays behind
                    os.rename(f'{self.base}/Hörbücher/Neu und lang', f'{self.t}/weg')
                    self.assertTrue(self.sync(tidy=True)[0])
                    have = self.img.inside()
                    self.assertEqual(set(have), {self.owl.MARK, self.owl.LIST, self.owl.SPARE, *json.loads(have[self.owl.LIST])['dateien']})
                    os.rename(f'{self.t}/weg', f'{self.base}/Hörbücher/Neu und lang')
                self.assertTrue(self.sync()[0])
                self.right()
                self.assertEqual(self.img.outside(), self.before)

    def test_full_drive(self):
        free = self.img.fat.count(0) * 512 * self.img.PER
        self.img.write(['Photos', 'viele.avi'], None, sparse=free - (10 << 20) - 150000)
        before = self.img.outside()
        good, text = self.sync()
        self.assertFalse(good)
        self.assertIn('zu wenig Platz', text)
        self.assertEqual([k for k in self.img.inside() if k != 'uhr.txt'], [])
        self.assertEqual(self.img.outside(), before)

    def test_full_in_the_middle(self):
        """somebody else has taken the room meanwhile"""
        self.owl.RESERVE = -10 ** 10
        free = self.img.fat.count(0) * 512 * self.img.PER
        self.img.write(['Photos', 'viele.avi'], None, sparse=free - 160000)
        before = self.img.outside()
        with self.assertRaises(OSError) as e:
            self.sync()
        self.assertEqual(e.exception.errno, errno.ENOSPC)
        self.assertNotIn(self.owl.TEMP, self.img.inside())
        self.assertEqual(self.img.outside(), before)

    def test_wrong_bit(self):
        self.sync()
        have = self.img.inside()
        self.pc('Inhalt/content.bin', noise('neuer inhalt', 4000))
        with self.assertRaises(self.owl.Fail):
            self.sync(spoil=True)
        self.assertEqual(self.img.inside(), have)               # the old file is still there, whole


class Program(World):
    """the whole program with a plain folder"""

    def test_first_use_and_dry_run(self):
        self.library()
        d = self.plug()
        before, home = self.snap(d), self.snap(self.home)
        out = self.cli('sync', '--dry-run')
        self.assertIn('Nichts wurde geändert', out)
        self.assertIn('Der Bär im Schnee', out)
        self.cli('status')
        self.assertEqual((self.snap(d), self.snap(self.home)), (before, home))
        self.assertIn('habe nichts auf ihr geändert', self.cli('sync', ok=1).replace('Ich habe', 'habe'))    # nobody there to answer
        self.assertEqual(self.snap(d), before)
        self.assertNotIn('unmount', self.calls())               # perhaps it is not a watch: it stays as it was
        out = self.cli('sync', '--name', 'Mia\x07  Sophie-Lou zu lang')
        self.assertIn('Du kannst die Uhr jetzt abziehen.', out)
        self.assertIn('name=Mia Sophie-L\r\n', open(f'{d}/OWL/uhr.txt', newline='').read())
        self.assertEqual(self.snap(d, 'owl'), before)
        self.assertEqual(self.audio(d), sorted(['Der Bär im Schnee', 'Grüße vom Mond', 'Lieder für früh', 'Musik']))
        self.assertIn('"unmount"', self.calls())
        self.assertNotIn('NEVERSHOWN', self.calls() + out + open(f'{self.home}/.local/state/owl-link/log.txt').read())

    def test_question_in_terminal(self):
        self.pc('Kalender/a.ics', b'1')
        d = self.plug()
        for answers, there in (('n\n', False), ('j\nJön\n', True)):
            pid, fd = pty.fork()
            if not pid:
                os.execv(sys.executable, [sys.executable, self.tool, 'sync', '--eingehaengt'])
            os.write(fd, answers.encode())
            with contextlib.suppress(OSError):
                while os.read(fd, 1000):
                    pass
            os.waitpid(pid, 0)
            self.assertEqual(os.path.exists(f'{d}/OWL'), there)
        self.assertIn('name=Jön', open(f'{d}/OWL/uhr.txt').read())

    def test_wrong_drives_are_not_touched(self):
        self.library()
        for i, k in enumerate(({'usb': ('0e8d', '0003')}, {'usb': ('0781', '5567')}, {'blocks': 30720000}, {'blocks': 0}, {'parts': 2}, {'parts': 0}, {'fs': 'ext4'})):
            with self.subTest(**k):
                d = self.plug('sdc', **k)
                before = self.snap(d)
                out = self.cli('sync', '--name', 'Mia', ok=1)
                self.assertEqual(self.snap(d), before)
                self.assertNotIn('--name', self.calls())
                if 'fs' not in k:
                    self.assertEqual(self.calls(), '', out)     # not even mounted
                self.unplug('sdc')
        self.assertIn('Keine Uhr', self.cli('sync', ok=1))

    def test_two_watches(self):
        self.library()
        a, b = self.plug('sdb'), self.plug('sdc', vendor={'x.txt': 10})
        self.assertIn('nur eine Uhr', self.cli('sync', '--name', 'Mia', ok=1))
        self.unplug('sdc')
        self.cli('sync', '--name', 'Mia')
        self.unplug('sdb')
        self.plug('sdc', vendor={'x.txt': 10})
        self.cli('sync', '--name', 'Ida')
        self.unplug('sdc')
        self.assertIn('Welche Uhr', self.cli('auswahl', '--nein', 'mond', ok=1))
        self.cli('auswahl', '--uhr', 'Mia', '--nein', 'mond')
        self.cli('auswahl', '--uhr', 'ida', '--nein', 'der bär im schnee', '--nein', 'Einzeln')
        self.plug('sdb')
        self.plug('sdc', vendor={'x.txt': 10})
        self.pc('Hörbücher/Neues Buch/1.mp3', noise('neues', 3000))
        self.cli('sync', '--aufraeumen')
        self.assertEqual(self.audio(a), ['Der Bär im Schnee', 'Lieder für früh', 'Musik', 'Neues Buch'])
        self.assertEqual(self.audio(b), ['Grüße vom Mond', 'Lieder für früh', 'Neues Buch'])
        self.assertEqual([len(os.listdir(f'{x}/OWL/HOEREN')) - 1 for x in (a, b)], [4, 3])
        self.assertEqual(sorted(os.listdir(f'{self.base}/Uhren')), ['Ida.txt', 'Mia.txt'])

    def test_name_comes_from_the_watch(self):
        """the app has written OWL/uhr.txt, later a parent changes the name on the watch"""
        self.library()
        d = self.plug()
        os.mkdir(f'{d}/owl')                                    # the firmware writes small letters
        mark = 'OWL-UHR\nversion=1\nname={}\nnummer=0123456789abcdef\nfarbe=blau\n'
        open(f'{d}/owl/uhr.txt', 'w').write(mark.format('Zoé'))
        self.assertIn('Uhr von Zoé ist verbunden', self.cli('sync', ok=1))         # known name, new computer: asks before it copies
        self.assertEqual(os.listdir(f'{d}/owl'), ['uhr.txt'])
        self.cli('sync', '--name', 'ja')
        self.assertTrue(os.path.exists(f'{self.base}/Uhren/Zoé.txt'))
        self.cli('auswahl', '--nein', 'Mond')
        open(f'{d}/owl/uhr.txt', 'w').write(mark.format('Zoe 2'))
        self.plug(vendor={})
        self.assertIn('Uhr von Zoe 2 ist verbunden', self.cli('sync'))
        self.assertEqual(os.listdir(f'{self.base}/Uhren'), ['Zoe 2.txt'])
        self.assertIn('nein Hörbücher/Grüße vom Mond.mp3', open(f'{self.base}/Uhren/Zoe 2.txt').read())
        open(f'{d}/owl/uhr.txt', 'w').write(mark.format(''))     # no name any more: the number and unknown lines stay
        self.plug(vendor={})
        self.cli('sync', '--name', 'Pia')
        self.assertEqual(open(f'{d}/owl/uhr.txt').read(), mark.format('Pia'))
        self.assertFalse(os.path.exists(f'{d}/OWL'))

    def test_strange_names(self):
        o = self.owl
        self.assertEqual(o.fat_name(unicodedata.normalize('NFD', 'Bär: "Wo?" 🐻. ')), 'Bär_ _Wo__ _')
        self.assertEqual(o.fat_name('..'), '_')
        self.assertEqual(len(o.fat_name('ä' * 300 + '.mp3')), 100)
        for i, n in enumerate(('a?.ics', 'a:.ics', 'A_.ics', unicodedata.normalize('NFD', 'Müll.ics'), '.versteckt', 'halb.part')):
            self.pc(f'Kalender/{n}', bytes([i]))
        d = self.plug()
        self.cli('sync', '--name', 'Mia')
        self.assertEqual(sorted(os.listdir(f'{d}/OWL/KALENDER')), ['A_.ics', 'Müll.ics', 'a_ (2).ics', 'a_ (3).ics'])
        self.assertIn('Alles ist schon', self.cli('sync'))

    def test_only_own_files(self):
        """what somebody else has put into OWL is neither replaced nor removed, and no path leads out of OWL"""
        self.library()
        d = self.plug()
        for p in ('KALENDER/Übung.ics', 'KALENDER/eigenes.ics', 'aufnahme.amr'):
            os.makedirs(os.path.dirname(f'{d}/OWL/{p}'), exist_ok=True)
            open(f'{d}/OWL/{p}', 'w').write('from the watch')
        os.symlink(f'{d}/Photos', f'{d}/OWL/INHALT')
        before = self.snap(d, 'owl')
        r = subprocess.run([sys.executable, self.tool, 'sync', '--name', 'Mia', '--aufraeumen'], capture_output=True, text=True, stdin=subprocess.DEVNULL)
        self.assertEqual(r.returncode, 1)                       # INHALT is a link: refused
        os.unlink(f'{d}/OWL/INHALT')
        self.cli('sync', '--aufraeumen')
        for p in ('KALENDER/Übung.ics', 'KALENDER/eigenes.ics', 'aufnahme.amr'):
            self.assertEqual(open(f'{d}/OWL/{p}').read(), 'from the watch')
        open(f'{d}/OWL/INHALT/content.bin', 'a').write('changed on the watch')
        shutil.rmtree(f'{self.base}/Inhalt'), os.mkdir(f'{self.base}/Inhalt')
        self.cli('sync', '--aufraeumen')
        self.assertTrue(os.path.exists(f'{d}/OWL/INHALT/content.bin'))
        self.assertEqual(self.snap(d, 'owl'), before)
        drive = self.owl.Drive(d)
        for bad in ('../x', 'HOEREN/../../x', '/etc/x', 'a//b', '', 'a\\b', '.'):
            for f in (lambda: drive.put(bad, [b'1']), lambda: drive.remove(bad), lambda: drive.read(bad)):
                self.assertRaises(ValueError, f)
        drive.close()
        ro = self.owl.Drive(d, readonly=True)
        self.assertRaises(PermissionError, ro.put, 'x', [b'1'])
        ro.close()

    def test_missing_folder_and_broken_book(self):
        """no reason to remove anything: a folder of the computer is gone, or a book cannot be made again"""
        self.library()
        d = self.plug()
        self.cli('sync', '--name', 'Mia')
        have = self.snap(f'{d}/OWL/HOEREN')
        os.rename(f'{self.base}/Musik', f'{self.t}/weg')
        shutil.move(f'{self.base}/Hörbücher', f'{self.t}/weg2')
        self.cli('sync', '--aufraeumen')
        self.assertEqual({k for k in self.snap(f'{d}/OWL/HOEREN') if k != 'LISTE.BIN'}, {k for k in have if k != 'LISTE.BIN'})
        shutil.rmtree(f'{self.base}/Musik'), shutil.rmtree(f'{self.base}/Hörbücher')
        os.rename(f'{self.t}/weg', f'{self.base}/Musik'), os.rename(f'{self.t}/weg2', f'{self.base}/Hörbücher')
        self.cli('sync')
        self.assertEqual(len(self.audio(d)), 4)
        self.pc('Hörbücher/Der Bär im Schnee/04.mp3', b'more')
        text = open(self.owl.HOERBUCH).read()
        open(self.owl.HOERBUCH, 'w').write(text.replace("'kaputt' in q", "'Schnee' in q"))
        out = self.cli('sync', '--aufraeumen', ok=1)
        self.assertIn('Das Buch ist kaputt.', out)
        self.assertNotIn('Alles ist schon', out)
        self.assertEqual(len(self.audio(d)), 4)
        self.assertEqual(set(self.snap(f'{d}/OWL/HOEREN')), set(have))

    def test_killed_while_copying(self):
        for i in range(40):
            self.pc(f'Kalender/{i:02}.ics', noise(i, 400000))
        d = self.plug()
        before = self.snap(d)
        for delay in (0.15, 0.25, 0.3, 0.35, 0.4):
            p = subprocess.Popen([sys.executable, self.tool, 'sync', '--name', 'Mia', '--eingehaengt'], stdout=subprocess.DEVNULL)
            time.sleep(delay)
            p.send_signal(signal.SIGKILL)
            p.wait()
            for f in glob_files(f'{d}/OWL/KALENDER'):           # a file with its right name is always whole
                self.assertEqual(open(f, 'rb').read(), noise(int(os.path.basename(f)[:2]), 400000))
        self.cli('sync', '--name', 'Mia')
        self.assertEqual(len(glob_files(f'{d}/OWL/KALENDER')), 40)
        self.assertFalse(os.path.exists(f'{d}/OWL/owl-link.tmp'))
        self.assertEqual(self.snap(d, 'owl'), before)

    def test_drive_vanishes(self):
        """after the cable is out nothing may land in the empty mount folder of the computer"""
        self.pc('Kalender/a.ics', b'1' * 1000)
        d = self.plug()
        drive = self.owl.Drive(d)
        drive.put('uhr.txt', [b'x'])
        os.rename(d, d + ' weg')
        os.mkdir(d)
        drive.put('KALENDER/a.ics', [b'x'])                     # goes to the drive that was opened, wherever it is now
        self.assertEqual(os.listdir(d), [])
        drive.close()
        dev = self.owl.devices()[0]
        self.assertRaises(self.owl.Fail, self.owl.Drive, d, '0:1')
        self.unplug()
        self.assertFalse(self.owl.still_there(dev))
        with self.assertRaises(self.owl.Fail):
            self.owl.mounted(dev, 0)

    def test_mounted_by_nobody(self):
        self.pc('Kalender/a.ics', b'1')
        d = self.plug(mount=False)
        self.assertIn('noch nicht geöffnet', self.cli('status'))
        before = self.snap(d)
        self.cli('sync', '--dry-run')
        self.assertIn('"-o", "ro"', self.calls())
        self.assertEqual(self.snap(d), before)
        self.cli('sync', '--name', 'Mia')
        self.assertTrue(os.path.exists(f'{d}/OWL/KALENDER/a.ics'))
        self.plug(mount=False, vendor={})
        self.fake(busy=1)
        self.assertIn('ein anderes Programm', self.cli('sync'))

    def test_install_and_remove(self):
        before = self.snap(self.home)
        self.cli('install')
        unit = open(f'{self.home}/.config/systemd/user/owl-link.service').read()
        self.assertIn(f'"{self.tool}" watch', unit)
        self.assertIn('StandardOutput=null\nStandardError=null', unit)
        self.assertIn('WantedBy=graphical-session.target', unit)
        self.assertIn('"enable", "--now", "owl-link.service"', self.calls())
        self.assertEqual(sorted(os.listdir(self.base)), sorted(['Musik', 'Hörbücher', 'Kalender', 'Inhalt', 'Uhren']))
        tool = shutil.which('systemd-analyze', path='/usr/bin:/bin')
        if tool:
            r = subprocess.run([tool, 'verify', '--user', f'{self.home}/.config/systemd/user/owl-link.service'], capture_output=True, text=True)
            self.assertNotIn('owl-link.service', r.stderr)
        self.pc('Musik/bleibt.mp3', b'1')
        self.cli('remove')
        self.assertIn('"disable", "--now", "owl-link.service"', self.calls())
        left = {k for k, v in self.snap(self.home).items() if k not in before and v[3]}
        self.assertEqual(left, {'OwlWatch/Musik/bleibt.mp3'})

    def test_service(self):
        """plug in, message, first questions as windows, copy, message, and never a removal by itself"""
        self.library()
        d = self.plug()
        self.fake(zenity=['', 'Lotte'])
        people = self.owl.People(service=True)
        plugs = [lambda: None, lambda: (self.pc('Kalender/neu.ics', b'2'), shutil.rmtree(f'{self.base}/Hörbücher/Der Bär im Schnee'), self.plug(vendor={}))]

        class Cable:
            def wait(self): plugs.pop(0)()
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.owl.watch(self.base, people, Cable(), 4)
        notes = [json.loads(l[12:])[-2:] for l in self.calls().splitlines() if l.startswith('notify-send')]
        self.assertEqual(notes[0][0], 'Owl Watch ist verbunden')
        self.assertRegex(notes[0][1], r'^\d+ MB frei$')
        self.assertIn('Du kannst die Uhr jetzt abziehen.', notes[1])
        self.assertEqual(notes[2][0], 'Uhr von Lotte ist verbunden')
        self.assertIn('nicht mehr ausgewählt', notes[3][0])
        self.assertTrue(os.path.exists(f'{d}/OWL/KALENDER/neu.ics'))
        self.assertEqual(len(os.listdir(f'{d}/OWL/HOEREN')), 5)
        self.assertEqual(len(self.audio(d)), 3)                 # still on the watch, but not in the list of the child

    def test_name_stays_out_of_the_journal(self):
        """the output of a service of systemd goes to the journal. Even then nothing is printed, also not when something goes wrong"""
        self.pc('Kalender/a.ics', b'1')
        d = self.plug()
        self.cli('sync', '--name', 'Geheim')
        self.plug(vendor={})
        shutil.rmtree(f'{self.base}/Uhren')
        self.pc('Kalender/Geheim.ics', b'2')
        for how in ('good', 'bad'):
            self.fake(zenity=[''])
            if how == 'bad':                                    # the choice cannot be stored
                self.plug(vendor={})
                shutil.rmtree(f'{self.base}/Uhren')
                open(f'{self.base}/Uhren', 'w').close()
            with open(f'{self.t}/journal', 'w') as j:
                s = os.fstat(j.fileno())
                p = subprocess.Popen([sys.executable, self.tool, 'watch'], stdout=j, stderr=j, stdin=subprocess.DEVNULL, env={**os.environ, 'JOURNAL_STREAM': f'{s.st_dev}:{s.st_ino}'})
                time.sleep(1.5)
                p.terminate()
                p.wait()
            self.assertEqual(open(f'{self.t}/journal').read(), '')
        self.assertTrue(os.path.exists(f'{d}/OWL/KALENDER/Geheim.ics'))
        self.assertEqual(self.calls().count('Uhr von Geheim ist verbunden'), 2)
        self.assertEqual(self.calls().count('Auf dem Computer ging etwas nicht'), 1)
        self.assertEqual(os.stat(f'{self.home}/.local/state/owl-link/log.txt').st_mode & 0o77, 0)

    def test_kernel_messages(self):
        """the socket opens without root, and only messages about disks wake us"""
        e = self.owl.Events()
        e.s.close()
        self.assertTrue(e.about_disks(b'add@/devices/x/block/sdb\0ACTION=add\0SUBSYSTEM=block\0DEVNAME=sdb\0'))
        self.assertFalse(e.about_disks(b'add@/devices/x\0ACTION=add\0SUBSYSTEM=usb\0PRODUCT=e8d/3/100\0'))

        class Fake:
            def __init__(self): self.q = [(b'x\0SUBSYSTEM=block', (99, 1)), (b'x\0SUBSYSTEM=usb', (0, 1)), (b'x\0SUBSYSTEM=block', (0, 1)), None]
            def recvfrom(self, n):
                m = self.q.pop(0)
                if m is None:
                    raise OSError(errno.ENOBUFS, 'lost')
                return m
        e.s = Fake()
        e.wait()
        self.assertEqual(len(e.s.q), 1)                         # the one of another process was not believed
        e.wait()

    def test_one_at_a_time(self):
        self.plug()
        with self.owl.only_one():
            self.assertIn('arbeitet gerade schon', self.cli('sync', ok=1))

    def test_with_the_real_hoerbuch(self):
        ff = REAL_FFMPEG or shutil.which('ffmpeg', path='/usr/bin:/usr/local/bin')
        if not ff or not os.path.exists(f'{HERE}/hoerbuch.py'):
            self.skipTest('no ffmpeg')
        os.environ['FFMPEG'] = ff
        self.tool = f'{HERE}/owl-link'
        for n, f in (('Hörbücher/Der Bär/01 Anfang.wav', 440), ('Hörbücher/Der Bär/02 Ende.wav', 660), ('Musik/Eins.wav', 550), ('Musik/Zwei.wav', 330)):
            with wave.open(self.pc(n, b''), 'wb') as w:
                w.setparams((1, 2, 8000, 0, 'NONE', ''))
                w.writeframes(b''.join(struct.pack('<h', 9000 if i * f // 4000 % 2 else -9000) for i in range(24000)))
        d = self.plug()
        self.cli('sync', '--name', 'Mia')
        b = open(f'{d}/OWL/HOEREN/LISTE.BIN', 'rb').read()
        self.assertEqual((b[:4], struct.unpack_from('<I', b, 16)[0]), (b'OWLH', 2))
        self.assertIn('Der Bär'.encode(), b)
        self.assertEqual(sum(f.endswith('.MP3') for _, _, fs in os.walk(f'{d}/OWL') for f in fs), 4)
        self.assertIn('Alles ist schon', self.cli('sync'))


def glob_files(d): return [os.path.join(d, f) for f in sorted(os.listdir(d))] if os.path.isdir(d) else []


REAL_FFMPEG = os.environ.get('FFMPEG')
if __name__ == '__main__':
    unittest.main(warnings='ignore')
