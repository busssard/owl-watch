"""The real ./restore against a watch in loader mode. The real helper programs run in the ARM emulator."""
import hashlib, os, pathlib, pty, random, select, struct, subprocess, sys, threading, time, tty
from sim import *


class Watch:
    """the factory loader of the chip on a serial line, then the helper that restore sends"""
    def __init__(s, nor, chip=0x6261, drop=0, adc=710, fuse=0x1ABC5678, refuse=False, lost=None, pulled=False):
        """lost: the cable is pulled ('byte', n) after n bytes for the helper or ('step', n) while the flash does its erase or write number n.
        pulled: also wait for the restart after a normal end. refuse: the loader does not give the word at 0xA01C0108"""
        s.nor = nor; s.chip = chip; s.drop = drop; s.refuse = refuse; s.lost = lost or ('', 0); s.pulled = pulled; s.res = None; s.ran = False; s.c = Chip(nor); s.c.regs.update(adc=adc, fuse=fuse)
    def serve(s, m):
        c = s.c; u = c.uc; rx = bytearray(); tot = [0]
        def pull():                                              # the PC sees the end of the line, the watch goes on with its battery
            c.unplugged = True; rx.clear(); null = os.open(os.devnull, os.O_RDWR); os.dup2(null, m); os.close(null)
        def step(n):
            if s.lost == ('step', n): pull()
        s.nor.step = step
        def rd(n):
            while len(rx) < n:
                d = os.read(m, 65536)
                if not d: raise OSError('end of the line')
                rx.extend(d)
            b = bytes(rx[:n]); del rx[:n]; return b
        def wr(b):
            while b: b = b[os.write(m, b):]
        def e(n): b = rd(n); wr(b); return int.from_bytes(b, 'big')
        for x, y in zip(b'\xa0\x0a\x50\x05', b'\x5f\xf5\xaf\xfa'):
            while rd(1)[0] != x: pass
            wr(bytes([y]))
        while 1:
            k = e(1)
            if k == 0xD0:
                a, n = e(4), e(4)
                if s.refuse and a & ~3 == 0xA01C0108: wr(b'\x1d\x0c'); continue
                wr(b'\0\0' + struct.pack('>H', s.chip if a == 0x80000008 else c.r(u, a - 0xA0000000, 4, 0) & 0xFFFF) + b'\0\0')
            elif k == 0xD2: a, n = e(4), e(4); wr(b'\0\0'); c.regs[a] = e(2); c.wrote.add(a); wr(b'\0\0')
            elif k == 0xD7:
                a, n, _ = e(4), e(4), e(4); wr(b'\0\0'); d = rd(n); assert a == 0x70008000 and n <= 4096; u.mem_write(a, d); x = 0
                for i in range(0, n, 2): x ^= d[i] | d[i + 1] << 8
                wr(struct.pack('>HH', x, 0))
            elif k == 0xD5: a = e(4); wr(b'\0\0'); s.ran = True; break
            elif k == 0xA0: pass
            else: raise SystemExit(f'loader command {k:02x}')
        T, U, P = 0xFFF03000, 0xFFF03030, 0xFFF03060
        u.mem_write(P, struct.pack('<II', T, U))
        for i in range(8): u.mem_write(0xFFF04000 + i * 16, b'\x1e\xff\x2f\xe1'); u.mem_write(U + 16 + i * 4, struct.pack('<I', 0xFFF04000 + i * 16))
        for i in range(12): u.mem_write(T + i * 4, struct.pack('<I', 0xFFF05000))
        u.mem_write(0xFFF01794, b'\x00\xb5\x00\xbd')              # push {lr}, pop {pc}: the USB service of the factory loader
        out = bytearray(); count = lambda: u.mem_write(0x700048F0, struct.pack('<I', len(rx)))
        def service(u, addr, size, _):
            if out: wr(bytes(out)); out.clear()
            if c.unplugged or rx: return
            if select.select([m], [], [], 0.01)[0]:
                try: rx.extend(os.read(m, 65536))
                except OSError:                                  # the tool has ended
                    if not s.pulled: raise
                    pull()
            count()
        u.hook_add(UC_HOOK_CODE, service, begin=0xFFF01794, end=0xFFF01795)
        def brom(u, addr, size, _):
            i = (addr - 0xFFF04000) // 16
            if i in (0, 2, 4):
                if out: wr(bytes(out)); out.clear()
                n = {0: 1, 2: 2, 4: 4}[i]
                tot[0] += n
                if s.drop and tot[0] > s.drop: rd(1); s.drop = 0        # one byte vanishes on the way
                u.reg_write(UC_ARM_REG_R0, int.from_bytes(rd(n), 'big'))
                if s.lost[0] == 'byte' and tot[0] == s.lost[1]: pull()
                count()
            elif i in (1, 3, 5): n = {1: 1, 3: 2, 5: 4}[i]; out.extend((u.reg_read(UC_ARM_REG_R0) & (1 << 8 * n) - 1).to_bytes(n, 'big'))
        u.hook_add(UC_HOOK_CODE, brom, begin=0xFFF04000, end=0xFFF0407F); u.reg_write(UC_ARM_REG_SP, 0x70007F00)
        u.emu_start(a, 0)
        if c.err: s.res = 'cut'
    def run(s, tmp, backup, *args, typed=''):
        m, sl = pty.openpty(); tty.setraw(m); tty.setraw(sl)
        def go():
            try: s.serve(m)
            except (OSError, UcError) as e: s.res = repr(e)
            finally:
                try: os.close(m)
                except OSError: pass
        t = threading.Thread(target=go, daemon=True); t.start()
        p = subprocess.Popen([sys.executable, LINUX + '/restore', '--port', os.ttyname(sl), '--wait', '60', '--backup', backup, *args],
                             stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=dict(os.environ, FLASH_BIN=tmp))
        try: o = p.communicate(typed.encode() + b'\n', timeout=400)[0].decode()
        finally: p.kill(); os.close(sl)                          # now the watch side sees the end of the line
        t.join(20)
        if t.is_alive(): raise RuntimeError('the simulated watch did not stop')
        return p.returncode, o.replace('\r', '\n')


def last(o):
    """the line that says how it ended"""
    l = [x.strip() for x in o.split('\n') if x.strip() and '%' not in x and not x.startswith('  written')]; k = [i for i, x in enumerate(l) if x.startswith(('To end:', 'NOT FINISHED'))]
    return l[k[0] - 1] if k and k[0] else l[-1] if l else 'no output'


def cases(tmp, img):
    """gives name, function. The function returns: right or not, one line about it, full output for a failure"""
    def backup(name, data, of):
        f = os.path.join(tmp, name); open(f, 'wb').write(data); open(f + '.sha256', 'w').write(hashlib.sha256(of).hexdigest() + '  ' + name + '\n'); return f
    good = backup('backup.bin', img, img); b = bytearray(img); b[99] ^= 1; torn = backup('torn.bin', b, img)
    d = bytearray(img)                                          # a watch with damage: 4 pieces of program, 1 of boot, 1 of files
    for a in (0x14000, 0x15000, 0x200000): d[a:a + 4096] = b'\xff' * 4096
    d[0x90010] ^= 1; d[0x2500] ^= 4; d[0x3E8000] ^= 0xFF
    want = bytearray(img); want[0x2500] ^= 4; want[0x3E8000] ^= 0xFF                      # right after a write without extra options
    def one(check, nor, *args, typed='', file=good, **watch):
        def f():
            n = Nor(**nor); w = Watch(n, **watch); r, o = w.run(tmp, file, *args, typed=typed); bad = n.bad[:3]
            now = [w.c.regs[a] for a in POWER]; before, after = map(list, zip(*POWER.values()))
            if now != after and (now != before or w.ran): bad.append('power registers')     # all of it or, when refused early, nothing
            if any(a >> 16 == 0xA01C for a in w.c.wrote): bad.append('wrote to the fuses')
            if (w.c.unplugged or w.pulled) and not w.c.restarted: bad.append('no restart without the cable')
            return not bad and check(r, o, n), last(o) + (f'  RULES BROKEN {bad}' if bad else ''), o
        return f
    clean = lambda n: n.er == n.pp == 0
    refused = lambda r, o, n: r == 2 and n.d == d and clean(n)
    yield 'id', one(lambda r, o, n: r == 0 and clean(n), dict(data=img), 'id')
    yield 'cable pulled after id: the watch restarts', one(lambda r, o, n: r == 0 and clean(n), dict(data=img), 'id', pulled=True)
    for fuse, say, why in ((0x1ABC5678, 'ON', 'bits give 1'), (0x2FFFFFFF, 'ON', 'bits give 2'), (0, 'OFF', 'bits give 0'), (0x3ABC5678, 'OFF', 'bits give 3'), (0xC0000001, 'OFF', 'only bits 30, 31'), (0x12341234, 'NOT KNOWN', 'both halves the same')):
        yield f'id, long press {say.lower()}, {why}', one(lambda r, o, n, fuse=fuse, say=say: r == 0 and clean(n) and o.count('LONG PRESS') == 1 and f'LONG PRESS: {say}.' in o and f'0x{fuse:08x}' in o, dict(data=img), 'id', fuse=fuse)
    yield 'id, the loader refuses that word', one(lambda r, o, n: r == 0 and clean(n) and 'LONG PRESS: NOT KNOWN.' in o and '4 MB. Good' in o, dict(data=img), 'id', refuse=True)
    yield 'watch and backup are the same', one(lambda r, o, n: r == 0 and clean(n) and 'bootloaders 0, program 0, file system 0' in o, dict(data=img))
    yield 'compare finds the damage, writes nothing', one(lambda r, o, n: r == 0 and n.d == d and clean(n) and 'bootloaders 1, program 4, file system 1' in o, dict(data=d))
    yield 'wrong phrase typed', one(lambda r, o, n: r == 1 and n.d == d and clean(n), dict(data=d), '--write', typed='yes')
    yield 'write the program only', one(lambda r, o, n: r == 0 and n.d == want and n.er <= 4, dict(data=d), '--write', typed='WRITE 4')
    yield 'write everything', one(lambda r, o, n: r == 0 and n.d == img, dict(data=d), '--write', '--with-boot', '--with-files', typed='WRITE 6')
    yield 'a byte is lost on the way', one(lambda r, o, n: r == 0 and n.d == want, dict(data=d), '--write', typed='WRITE 4', drop=7000)
    yield 'flash is write protected', one(refused, dict(data=d, sr=0x1C), '--write', typed='WRITE 4')
    yield 'unknown flash chip', one(refused, dict(data=d, jid=0xEF4018), '--write', typed='WRITE 4')
    yield 'other main chip', one(refused, dict(data=d), '--write', typed='WRITE 4', chip=0x6260)
    yield 'battery too low', one(refused, dict(data=d), '--write', typed='WRITE 4', adc=600)
    yield 'backup file is damaged', one(refused, dict(data=d), '--write', typed='WRITE 4', file=torn)
    yield 'empty flash, compare', one(lambda r, o, n: r == 0 and clean(n), dict(data=b'\xff' * 0x400000))
    def cuts():                                                 # power goes away again and again, the same command always continues
        rounds, cur, rng, cut = 0, bytearray(d), random.Random(4), 0
        while 1:
            n = Nor(cur, cut=rng.randrange(3, 60) if rounds < 8 else None); n.rng = random.Random(rounds)
            left = sum(cur[a:a + 4096] != img[a:a + 4096] for a in range(0xA000, 0x3D5000, 4096)); w = Watch(n); r, o = w.run(tmp, good, '--write', typed=f'WRITE {left}')
            cur = n.d; rounds += 1; cut += w.res == 'cut'
            if n.bad: return False, f'RULES BROKEN {n.bad[:3]}', o
            if r == 0 or rounds > 20: return r == 0 and cur == want and cut > 0, f'{cut} power cuts, finished in round {rounds}', o
    yield 'power cuts while writing', cuts

    # an image as stock/patch.py makes it: one piece differs. The file system of the watch has gone on meanwhile
    AT = 0x1D3000; new = bytearray(img); new[AT + 0x75B:AT + 0x765] = bytes(b ^ 0xA5 for b in img[AT + 0x75B:AT + 0x765]); new = bytes(new)
    old = bytearray(img); old[0x3E8000] ^= 0xFF; done = bytearray(new); done[0x3E8000] ^= 0xFF
    if os.path.exists(LINUX + '/../stock/patch.py'):
        import importlib.util
        sp = importlib.util.spec_from_file_location('patch', LINUX + '/../stock/patch.py'); patch = importlib.util.module_from_spec(sp); sys.modules['patch'] = patch; sp.loader.exec_module(patch)
        assert patch.differences(img, new, patch.Layout()) == [AT]; changed = str(patch.save(os.path.join(tmp, 'changed.bin'), new))
    else: changed = backup('changed.bin', new, new)
    def go(data, file, write=True, **watch):
        n = Nor(data); w = Watch(n, **watch); r, o = w.run(tmp, file, *['--write'] * write, typed='WRITE 1' if write else ''); shown = o.split('Type  WRITE')[0]
        if n.bad or w.c.unplugged and not w.c.restarted: raise RuntimeError(f'{n.bad[:3]} or no restart without the cable\n{o}')
        return n, r, o, ('program 1, file system 1' in o and f'program: 0x{AT:06x}\n' in shown and 'file system: 0x3e8000\n' in shown) and (not write or f'1 piece of 4 KB from {file}:\n  0x{AT:06x}\n' in shown)
    def there_and_back():
        n, r, o, shown = go(old, changed, write=False)
        if r or not shown or n.d != old or n.er + n.pp: return False, 'comparing with the changed image', o
        n, r, o, shown = go(old, changed)
        if r or not shown or n.d != done or n.er != 1: return False, 'writing', o
        n, r, o, _ = go(done, changed)
        if r or n.er + n.pp or 'Nothing to write.' not in o: return False, 'writing it a second time', o
        n, r, o, shown = go(done, good); return r == 0 and shown and n.d == old and n.er == 1, 'one piece written, shown with its place before the question, and undone', o
    yield 'image of patch.py: write one piece, undo', there_and_back
    def lost(where, whole):
        def f():
            for a, b, file in ((old, done, changed), (done, old, good)):             # on the way there and on the way back
                n, r, o, shown = go(a, file, lost=where)
                if r != 2 or not shown or 'NOT FINISHED. Written so far: 0 of 1' not in o or n.d != (b if whole else a): return False, f'cable pulled at {where}', o
                n, r, o, _ = go(n.d, file)
                if r or n.d != b or n.er != (not whole): return False, 'the same command again', o
            return True, ('the piece was finished without the cable' if whole else 'nothing was erased') + ', the watch restarted, the same command again was enough. Undo the same'
        return f
    yield 'cable pulled while the piece arrives', lost(('byte', 3000), False)
    yield 'cable pulled during the erase', lost(('step', 1), True)
    yield 'cable pulled in the middle of writing', lost(('step', 17), True)
