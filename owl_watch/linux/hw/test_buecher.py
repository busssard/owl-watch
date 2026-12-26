#!/usr/bin/env python3
"""Tests linux/buecher with the pretend watch fake_writer.py: the real program for the watch, the real USB functions of the chip if BROM=brom.bin is given, and a storage
chip in a file. After every step the file system is looked at by fat16.py and, if it is there, by fsck.fat. No real watch and no real book is needed.

  BROM=brom.bin python3 test_buecher.py FOLDER [NAME ...]        FOLDER: a place for the chips, outside of the project"""
import base64, glob, json, os, random, shutil, struct, subprocess, sys, time, zlib
HERE = os.path.dirname(os.path.realpath(__file__)); ROOT = os.path.join(HERE, '../..'); sys.path.insert(0, os.path.join(ROOT, 'tools'))
sys.dont_write_bytecode = True
import fat16
OUT, bad = os.path.abspath(sys.argv[1]), []; os.makedirs(OUT, exist_ok=True); CALM = ['nice', '-n', '19']


def check(t, ok, more=''): print(('  good  ' if ok else '  BAD   ') + t, more, flush=True); ok or bad.append(t)


def old_files(path):
    """a chip like that of a watch: folders and files of other people, long names, deleted entries, gaps"""
    fat16.blank(path); f = fat16.File(path, True); r = random.Random(1); v = fat16.Volume(f.read, f.blocks); fat = bytearray(v.tables[0]); nxt = [2]; root = b''
    def put(d, gap=0):
        n = max(1, -(-len(d) // 8192)); c = list(range(nxt[0], nxt[0] + n)); nxt[0] += n + gap
        for a, b in zip(c, c[1:] + [0xFFFF]): struct.pack_into('<H', fat, 2 * a, b)
        for i, x in enumerate(c): f.write(v.lba(x), d[i * 8192:i * 8192 + 8192].ljust(8192, b'\0'))
        return c[0]
    def long(name, e):
        s = 0
        for x in e[:11]: s = ((s & 1) << 7) + (s >> 1) + x & 255
        u = (name.encode('utf-16le') + b'\0\0').ljust(-(-(len(name) * 2 + 2) // 26) * 26, b'\xff'); k = len(u) // 26
        return b''.join(bytes([i | (0x40 if i == k else 0)]) + (p := u[(i - 1) * 26:i * 26])[:10] + b'\x0f\0' + bytes([s]) + p[10:22] + b'\0\0' + p[22:] for i in range(k, 0, -1)) + e
    for d in ('PHOTOS', 'JHY36', 'STORY'):
        inside = b''
        for i in range(30):
            data = r.randbytes(r.randrange(0, 40000)); e = fat16.entry(f'F{i:02}.ABM', 0x20, put(data, r.randrange(3)) if data else 0, len(data), 1.6e9); inside += (b'\xe5' + e[1:]) if i % 7 == 3 else long(f'analog Bild {i}.abm', e)
            if i % 7 == 3 and data: c = struct.unpack_from('<H', e, 26)[0]; [struct.pack_into('<H', fat, 2 * x, 0) for x in range(c, c + max(1, -(-len(data) // 8192)))]
        me = nxt[0]; dot = fat16.entry('X', 0x10, me, 0, 1.6e9); put(b'.          ' + dot[11:] + b'..         ' + fat16.entry('X', 0x10, 0, 0, 1.6e9)[11:] + inside, 5); e = fat16.entry(d, 0x10, me, 0, 1.6e9); root += long('JH_Y36T47', e) if d == 'JHY36' else e
        root += b'\xe5' + e[1:]
    f.write(v.dir0, root.ljust(-(-len(root) // 512) * 512, b'\0')); [f.write(v.fat1 + k * v.spf, bytes(fat)) for k in (0, 1)]; f.close()


def look(path): f = fat16.File(path); v = fat16.Volume(f.read, f.blocks); c = {p: v.content(p) for p in v.files}; f.close(); return v, c
def fsck(path):
    if not shutil.which('fsck.fat'): return True
    part = path + '.part'; subprocess.run(['dd', f'if={path}', f'of={part}', 'bs=512', 'skip=496', f'count={983040 - 496 - 1024}', 'conv=sparse', 'status=none'], check=True); r = subprocess.run(['fsck.fat', '-n', part], capture_output=True, text=True); os.remove(part)
    return not (x := [l for l in r.stdout.split('\n') if l and 'label' not in l.lower() and 'fsck' not in l and 'files,' not in l and 'Leaving' not in l and 'TEST' not in l]) or x


def make_books(folder, which=2):
    s = open(os.path.join(ROOT, 'page/owl-books.js')).read(); b = {k: base64.b64decode(v) for k, v in json.loads(s[s.index('{'):s.rindex('}') + 1]).items()}; shutil.rmtree(folder, ignore_errors=True)
    import hoerbuch
    d, books = b['LISTE.BIN'], {}
    w = struct.unpack(f'<{len(d) // 4}I', d); text = lambda a: d[a:d.index(b'\0', a)].decode()
    for i in range(which):
        q = w[(w[5] + 32 * i) // 4:][:8]; name = text(q[1]); os.makedirs(os.path.join(folder, name)); info = {'name': text(q[0]), 'key': q[2], 'kapitel': [[text(w[(w[7] + 8 * (q[3] + k)) // 4]), w[(w[7] + 8 * (q[3] + k)) // 4 + 1]] for k in range(q[4])], 'ms': list(w[w[9] // 4 + q[5]:][:q[6]]), 'bild': d[q[7]:q[7] + 5032].hex() if q[7] else ''}; books[name] = info
        for k, x in b.items():
            if k.startswith(name): open(os.path.join(folder, name, k.split('\\')[1]), 'wb').write(x)
    open(os.path.join(folder, 'LISTE.BIN'), 'wb').write(hoerbuch.liste(list(books.items())))


def run(chip, *words, answer='ja\n', secs=110, until=lambda: False, **env):
    e = dict(os.environ, **{k: str(v) for k, v in env.items()}); w = subprocess.Popen([*CALM, sys.executable, os.path.join(HERE, 'fake_writer.py'), chip], stdout=subprocess.PIPE, text=True, env=e); port = w.stdout.readline().strip()
    p = subprocess.Popen([*CALM, sys.executable, os.path.join(ROOT, 'linux/buecher'), *words, '--port', port, '--wait', '3', '--ordner', OUT + '/vorher'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=e)
    p.stdin.write(answer); p.stdin.close(); end = time.time() + secs
    while p.poll() is None and time.time() < end and w.poll() is None and not until(): time.sleep(.1)
    if p.poll() is None: time.sleep(1); p.kill()                                    # the watch is gone: nobody waits for it here
    said = p.stdout.read(); w.poll() is None and w.terminate(); w.wait(); return p.returncode, said, w.stdout.read()


def fresh(name): shutil.rmtree(OUT + '/vorher', ignore_errors=True); p = f'{OUT}/{name}.img'; os.path.exists(p) and os.remove(p); old_files(p); return p
def right(chip, before, folder, names, title):
    v, c = look(chip); same = all(c.get(p) == d for p, d in before.items()); check(f'{title}: all old files are byte for byte the same', same, len(before))
    want = {('OWL', 'HOEREN', n, f): open(os.path.join(folder, n, f), 'rb').read() for n in names for f in os.listdir(os.path.join(folder, n))}; check(f'{title}: all new files are right', all(c.get(p) == d for p, d in want.items()), len(want)); x = fsck(chip); check(f'{title}: the file system is in order', x is True and v.lost == 0, '' if x is True else x); return v, c


def simple():
    chip, B = fresh('simple'), OUT + '/books'; make_books(B, 1); _, before = look(chip); r, t, _ = run(chip, 'pruefen'); check('only looking', r == 0 and 'File system in order' in t and look(chip)[1] == before, t.strip().split('\n')[-1][:100])
    r, t, f = run(chip, 'schreiben', B, answer='nein\n'); check('"nein": nothing is written', r == 0 and look(chip)[1] == before and 'written 0 blocks' in f, f.strip())
    t0 = time.time(); r, t, f = run(chip, 'schreiben', B, LOG=OUT + '/order.txt'); check('the first book', r == 0 and 'each one read back' in t, t[-400:] if r else f'{time.time() - t0:.0f} s, {f.strip()}'); check('no fault seen by the models', 'none' in f, f.strip()); right(chip, before, B, ['SPIEL331'], 'first book')
    v, _ = look(chip); order = [int(x) for x in open(OUT + '/order.txt')]; kind = ''.join('d' if q >= v.data and not any(q in b and p in ((), ('OWL',), ('OWL', 'HOEREN')) for p, b in v.folders.items() if p == ()) else 'r' if q >= v.dir0 else 't' for q in order); check('order: data, tables, and the entry last', kind.rstrip('r').rstrip('t').strip('d') == '' and kind.endswith('tr'), f"{kind.count('d')} data, {kind.count('t')} table, {kind.count('r')} folder")
    r, t, f = run(chip, 'schreiben', B); check('the same again: nothing to do', r == 0 and 'in the watch already' in t and 'written 0 blocks' in f, f.strip()); make_books(B, 2); r, t, f = run(chip, 'schreiben', B); check('one more book', r == 0 and 'each one read back' in t, t[-300:] if r else f.strip()); v, c = right(chip, before, B, ['SPIEL331', 'KAEPT7E6'], 'second book')
    lists = sorted(p[-1] for p in c if 'LISTE' in p[-1]); check('a new list beside the old one', lists == ['LISTE.BIN', 'LISTE001.BIN'] and c[('OWL', 'HOEREN', 'LISTE001.BIN')] == open(B + '/LISTE.BIN', 'rb').read() and v.files[('OWL', 'HOEREN', 'LISTE001.BIN')][2][::-1] > v.files[('OWL', 'HOEREN', 'LISTE.BIN')][2][::-1], lists)
    p = os.path.join(B, 'SPIEL331', '002.MP3'); d = bytearray(open(p, 'rb').read()); d[-3] ^= 1; open(p, 'wb').write(d); r, t, f = run(chip, 'schreiben', B); check('another version of a book: refused', r == 2 and 'another version' in t and 'written 0' in f, t.strip()[-120:])


def unclean():
    B = OUT + '/books'; make_books(B, 1)
    def one(name, change, words):
        chip = fresh('unclean'); f = fat16.File(chip, True); v = fat16.Volume(f.read, f.blocks); change(f, v); f.close(); h = open(chip, 'rb'); a = zlib.crc32(h.read(600000)); h.close(); r, t, m = run(chip, 'schreiben', B); h = open(chip, 'rb'); b = zlib.crc32(h.read(600000)); h.close(); check(name, r == 2 and 'Nothing was written' in t and 'written 0 blocks' in m and a == b, t.strip().split('\n')[-1][:130] if words in t else 'OTHER REASON: ' + t.strip()[-300:])
    def poke(f, q, o, d): b = bytearray(f.read(q)); b[o:o + len(d)] = d; f.write(q, bytes(b))
    one('the two tables are different', lambda f, v: poke(f, v.fat1 + v.spf + 3, 10, b'\x01\x02'), 'different'); one('not closed properly', lambda f, v: [poke(f, v.fat1 + k * v.spf, 2, b'\xff\x7f') for k in (0, 1)], 'closed')
    def cross(f, v): a, b = [x[1] for x in v.files.values() if len(x[1]) > 2][:2]; [poke(f, v.fat1 + k * v.spf + a[0] // 256, a[0] % 256 * 2, struct.pack('<H', b[1])) for k in (0, 1)]
    one('two files share a part', cross, 'not in order'); one('a file leads into free space', lambda f, v: [poke(f, v.fat1 + k * v.spf + c // 256, c % 256 * 2, b'\0\0') for c in [[x[1] for x in v.files.values() if len(x[1]) > 2][0][1]] for k in (0, 1)], 'not in order')
    one('a file with the name OWL', lambda f, v: poke(f, v.dir0, 0, b'OWL        \x20'), 'does not allow'); one('another partition table', lambda f, v: poke(f, 0, 450, b'\x0b'), 'unknown'); one('two partitions', lambda f, v: poke(f, 0, 462, b'\0\0\0\0\x06\0\0\0\0\x10\0\0\0\x10\0\0'), 'unknown')


def broken_off():
    """the power goes off after so many blocks, everywhere. Afterwards the watch must be as before, and the same command finishes the work"""
    B = OUT + '/books'; make_books(B, 2); chip = fresh('cut'); _, before = look(chip); shutil.copy(chip, OUT + '/cut0.img'); r, t, f = run(chip, 'schreiben', B); total = int(f.split()[1]); print('  the whole work writes', total, 'blocks'); r = random.Random(4); worst = 0
    for cut in [1, 200, r.randrange(300, total - 10)] + list(range(total - 3, total + 1)):
        subprocess.run(['cp', '--sparse=always', OUT + '/cut0.img', chip], check=True); shutil.rmtree(OUT + '/vorher', ignore_errors=True); run(chip, 'schreiben', B, CUT=cut); h = fat16.File(chip); stage = 'in order'
        try: v = fat16.Volume(h.read, h.blocks); new = any(p[0] == 'OWL' for p in v.files); ok = all(v.content(p) == d for p, d in before.items())
        except fat16.Unclean as e:                                                  # in the middle of the tables: seen by nobody but the one who compares both
            stage = 'tables differ'; new = False; t1 = h.read(496 + 8, 240); v = fat16.Volume(lambda q, n=1: t1 if q == 496 + 8 + 240 and n == 240 else h.read(q, n), h.blocks); ok = all(v.content(p) == d for p, d in before.items())
        h.close(); check(f'power off after block {cut} of {total}: old files are whole, {"everything" if new else "nothing"} new is seen', ok and new == (cut >= total), stage); r_, t, f = run(chip, 'schreiben', B); done = r_ == 0; n = int(f.split()[1]) if f else -1
        v, c = look(chip); check('   the same command finishes it', done and all(c.get(p) == d for p, d in before.items()) and sum(p[0] == 'OWL' for p in c) == 7 and v.lost == 0, f'{n} blocks more' if done else t[-300:])


def stopped():
    """stopped by hand in the middle of a longer work: it goes on and does not begin again"""
    chip = fresh('stop'); big = OUT + '/big'; make_books(big, 2); p = os.path.join(big, 'KAEPT7E6', '003.MP3'); open(p, 'ab').write(random.Random(2).randbytes(12_000_000)); 
    def far():                                                                      # by the place in the work, not by a time: the PC may be busy
        try: return max(json.load(open(x)).get('weit', 0) for x in glob.glob(OUT + '/vorher/*/*/arbeit.json')) >= 60
        except ValueError: return False                                             # not there yet, or just being written
    _, _, f = run(chip, 'schreiben', big, until=far); one = int(f.split()[1]); check('stopped in the middle', 4000 < one < 22000, f'after {one} of about 24500 blocks')
    r_, t, f = run(chip, 'schreiben', big); n = int(f.split()[1]) if f else 0
    v, c = look(chip); check('stopped after some seconds: goes on where it was', r_ == 0 and 'Going on' in t and 1000 < n < 20000, f'{n} blocks were still to be written' if r_ == 0 else t[-300:]); check('the large file is right', c[('OWL', 'HOEREN', 'KAEPT7E6', '003.MP3')] == open(p, 'rb').read())
    x = fsck(chip); check('the file system is in order', x is True, '' if x is True else x)


def line():
    """a bad line, a bad block, a chip that does not know the quick way, another fixed memory of the chip"""
    B = OUT + '/books'; make_books(B, 1)
    for name, env in (('one byte in 60000 is lost', dict(LOSE=60000)), ('one block is stored wrong', dict(BADWRITE=150)), ('no writing of many blocks', dict(NOMANY=1)), ('another fixed memory', dict(BROM=''))):
        chip = fresh('line'); _, before = look(chip); r, t, f = run(chip, 'schreiben', B, **env); check(name, r == 0 and 'each one read back' in t, t[-300:] if r else f.strip()[:120]); v, c = look(chip); check('   and all is right', all(c.get(p) == d for p, d in before.items()) and sum(p[0] == 'OWL' for p in c) == 4 and v.lost == 0)


def refuse():
    """a PC with a mistake: every wrong order must be refused by the watch itself"""
    from importlib.machinery import SourceFileLoader
    from importlib.util import module_from_spec, spec_from_loader
    l = SourceFileLoader('buecher', os.path.join(ROOT, 'linux/buecher')); b = module_from_spec(spec_from_loader('buecher', l)); l.exec_module(b); chip = fresh('refuse'); _, before = look(chip); h = open(chip, 'rb'); head = h.read(1016 * 512); r = random.Random(9)
    w = subprocess.Popen([*CALM, sys.executable, os.path.join(HERE, 'fake_writer.py'), chip], stdout=subprocess.PIPE, text=True, env=dict(os.environ, BADWRITE='0')); port = w.stdout.readline().strip(); p = b.Writer(dict(port=port, wait=3, plan='a', langsam=False), lambda s: None); assert p.running(); f = fat16.File(chip); v = fat16.Volume(f.read, f.blocks); B512 = bytes(512)
    e = lambda *a: p.send(*a)[0]; check('nothing before the watch has looked', [e('W', v.lba(v.free[0]), 1, B512), e('E', 0, 0, B512), e('V', v.dir0, 0, B512 * 2)] == [33] * 3); p.open(); g = p.ready(); check('the watch and the PC agree', g[0] == 0 and g[1:8] == (v.at, v.spc, v.count, v.spf, v.fat1, v.dir0, v.data) and g[8] == zlib.crc32(v.tables[0]))
    used = sorted(v.owner); n = 0
    for q in [0, 1, v.at, v.fat1, v.fat1 + v.spf, v.dir0, v.data - 1, v.lba(v.count + 2), f.blocks - 1, f.blocks, 2 ** 31, 2 ** 32 - 1] + [v.lba(r.choice(used)) + r.randrange(16) for _ in range(60)]: n += e('W', q, 1, B512) in (37, 38)
    check('data outside or in used parts', n == 72, n); edge = next(c for c in v.free if c - 1 in v.owner); check('across the edge into a used part', e('W', v.lba(edge) - 1, 2, B512 * 2) == 38 and e('W', v.lba(v.count + 1) + 15, 2, B512 * 2) == 37 and e('W', v.lba(v.free[0]), 0, b'') == 37)
    t = lambda k: bytearray(v.tables[0][k * 512:k * 512 + 512]); a = used[5]; k = a // 256; n = 0
    for val in (0, 0xFFFF, v.free[0], a): x = t(k); struct.pack_into('<H', x, a % 256 * 2, val if val != v.fat[a] else 3); n += e('E', k, 0, bytes(x)) == 38
    free = v.free[-1]; k = free // 256
    for val in (used[0], 1, 0xFFF7, v.count + 5): x = t(k); struct.pack_into('<H', x, free % 256 * 2, val); n += e('E', k, 1, bytes(x)) == 40
    x = t(0); x[2] ^= 1; n += e('E', 0, 0, bytes(x)) == 38; n += e('E', v.spf, 0, B512) == 37; n += e('E', 0, 2, bytes(t(0))) == 37; check('tables: used numbers, numbers of others, the first two, another place', n == 11, n)
    old = f.read(v.dir0); last = v.dir0 + 31; empty = f.read(last); ok = fat16.entry('OWL', 0x10, free, 0, 1.7e9); put = lambda b_, o, y: b_[:o] + y + b_[o + 32:]
    n = [e('V', last, 0, empty + put(empty, 0, y)) for y in (ok, fat16.entry('ANDERS', 0x10, free, 0, 1.7e9), fat16.entry('OWL', 0x20, free, 5, 1.7e9), fat16.entry('OWL', 0x10, used[3], 0, 1.7e9), b'owl' + ok[3:])]; check('folders: entry before its data, another name, a file, a used part, small letters', n == [42, 40, 40, 40, 40], n)
    n = [e('V', v.dir0, 0, old + put(old, 0, ok)), e('V', v.folders[('PHOTOS',)][0], 0, old + old), e('V', v.lba(free), 0, B512 * 2), e('V', last, 0, put(empty, 0, ok) + put(empty, 0, ok[:-1] + b'\1'))]; check('folders: over an old entry, in a folder of others, somewhere, a wrong picture of what is there', n[:3] == [38, 37, 37] and n[3] in (38, 39), n)
    bits = bytearray(8192); bits[used[7] >> 3] |= 1 << (used[7] & 7); n = [p.send('G', 1, 0, bytes(bits), 9)[0]]; n.append(e('W', v.lba(v.free[0]), 1, B512)); check('used parts named as our own unfinished ones: refused, and no writing afterwards', n == [38, 33], n)
    p.ready(); n = 0
    for _ in range(400): c = r.choice('WEV'); q = r.choice([r.randrange(2 ** 32), r.randrange(f.blocks), v.dir0 + r.randrange(32), v.fat1 + r.randrange(480), r.randrange(240), v.lba(r.choice(used))]); size = 2 if c == 'V' else 1; n += e(c, q, r.randrange(3) if c == 'E' else 1, r.randbytes(512 * size)) == 0
    h.seek(0); check('400 orders without sense', look(chip)[1] == before and h.read(1016 * 512) == head, f'{n} were allowed (data into free parts). Tables, folders and all old files are as before'); p.close(); w.terminate(); print('   ', w.stdout.read().strip()); h.close()


tests = dict(simple=simple, unclean=unclean, refuse=refuse, line=line, broken_off=broken_off, stopped=stopped)
for n, f in tests.items():
    if len(sys.argv) > 2 and n not in sys.argv[2:]: continue
    print(n, flush=True)
    try: f()
    except Exception as x:
        import traceback; check(f'{n} came to its end', False, traceback.format_exc()[-600:])
print('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); sys.exit(bool(bad))
