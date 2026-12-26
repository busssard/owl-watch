#!/usr/bin/env python3
"""Read-only backup of the watch's original firmware (MT6261).

  sudo python3 backup.py              into the folder backup
  sudo python3 backup.py --name NAME  into backup/NAME, for every further watch: each one has its own IMEI and calibration

Reads the flash in 64 KB blocks, twice, and keeps going after a disconnect:
just switch the watch on and off again. Nothing is ever written to the flash.
"""
import glob, hashlib, os, struct, sys, termios, time
sys.dont_write_bytecode = True
from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader

HERE = os.path.dirname(os.path.realpath(__file__))
_l = SourceFileLoader('owl', os.path.join(HERE, 'owl_watch/linux/owl'))
owl = module_from_spec(spec_from_loader('owl', _l)); _l.exec_module(owl)

BLOCK, SIZE = 0x10000, 0x400000
OUT = os.path.join(HERE, 'backup')
LOST = (OSError, owl.Fail, termios.error)


T0 = time.time()


def log(text):
    path = os.path.join(OUT, 'log.txt')
    with open(path, 'a') as f:
        f.write(f'{time.time() - T0:9.3f} {text}\n')
    own(path)


class Traced(owl.Port):
    """records what is said between computer and watch (long data is shortened)"""
    def write(self, b):
        log(f'> {bytes(b[:32]).hex()}'); super().write(b)

    def read(self, n, t=2.0):
        r = super().read(n, t)
        log(f'< {r[:32].hex() or "nothing"}' + (f' ... {len(r)} bytes' if len(r) > 32 else '') + (f' (wanted {n})' if len(r) < n else ''))
        return r


owl.Port = Traced


# The factory loader knows several dialects. It repeats every byte, even of commands it does not know.
WAYS = ['d0', 'a2', 'd1', 'fd']
QUICK = 0.6


def expect(p, n, what, t=QUICK):
    r = p.read(n, t)
    if len(r) != n:
        raise owl.Fail(f'{what}: no answer')
    return r


def say(p, b, what):
    p.write(b)
    r = p.read(len(b), QUICK)
    if r != b:
        raise owl.Fail(f'{what}: sent {b.hex()}, got {r.hex() or "nothing"}')


def status(p, what):
    v = int.from_bytes(expect(p, 2, what), 'big')
    if v >= 0x100:
        raise owl.Fail(f'{what}: refused with 0x{v:04x}')


def rd(p, way, addr, n):
    """read n bytes in the order they have in memory"""
    w = 4 if way == 'd1' else 2
    say(p, bytes.fromhex(way), f'read {way}'); say(p, struct.pack('>I', addr), 'address'); say(p, struct.pack('>I', n // w), 'length')
    if way != 'a2':
        status(p, 'read status')
    out = bytearray()
    while len(out) < n:
        out += expect(p, min(4096, n - len(out)), f'data at 0x{addr + len(out):x}', 3)
    if way != 'a2':
        status(p, 'read end')
    return b''.join(bytes(out[i:i + w])[::-1] for i in range(0, n, w))


def wr16(p, way, addr, val):
    """registers only: refuses every address that is not in the short list"""
    assert addr in (0xA0030000, 0xA0700A80, 0xA0700A28, 0xA0510000), hex(addr)
    old = way == 'a2'
    say(p, b'\xa1' if old else b'\xd2', 'write'); say(p, struct.pack('>I', addr), 'address'); say(p, struct.pack('>I', 1), 'length')
    if not old:
        status(p, 'write status')
    say(p, struct.pack('>H', val), 'value')
    if not old:
        status(p, 'write end')


def r16(p, way, addr):
    if way == 'd1':
        return struct.unpack('<I', rd(p, way, addr & ~3, 4))[0] >> (addr & 2) * 8 & 0xFFFF
    return struct.unpack('<H', rd(p, way, addr, 2))[0]


def sync(p):
    """greeting; an echoed a0 means that the loader already waits for commands"""
    for _ in range(20):
        p.write(b'\xa0'); r = p.read(1, 0.1)
        if r == b'\xa0':
            return 'already open'
        if r == b'\x5f':
            for c, want in zip(b'\x0a\x50\x05', b'\xf5\xaf\xfa'):
                p.write(bytes([c]))
                if p.read(1, 0.5) != bytes([want]):
                    raise owl.Fail('greeting was not completed')
            return 'greeted'
    raise owl.Fail('no greeting')


def find(opt):
    if not opt['port']:
        if os.geteuid():
            raise owl.Fail('Please start with sudo.')
        owl.driver()
    print('Waiting ... Plug in the watch while it is ON, then switch it OFF with its button.', flush=True)
    end = time.time() + opt['wait']
    while time.time() < end:
        for path in [opt['port']] if opt['port'] else glob.glob('/dev/ttyUSB*') + glob.glob('/dev/ttyACM*'):
            try:
                if not opt['port'] and not owl.is_brom(path):
                    continue
                p = Traced(path)
            except (OSError, termios.error):
                continue
            try:
                how = sync(p)
                log(f'--- connected ({how})'); print(f'\n>>> WATCH CONNECTED ({how})', flush=True)
                return p
            except LOST as e:
                log(f'no greeting: {e}'); os.close(p.fd); time.sleep(0.05)
        time.sleep(0.02)
    raise owl.Fail('No MediaTek loader found.')


def identify(p):
    """returns (way, chip number), tries the dialects one after the other"""
    for _ in range(len(WAYS)):
        way = WAYS[0]
        try:
            log(f'step: chip number, way {way}')
            if way == 'fd':
                say(p, b'\xfd', 'chip'); code = int.from_bytes(expect(p, 2, 'chip'), 'big'); status(p, 'chip status'); return 'd0', code
            for base in (0x80000000, 0xA0000000):
                code = r16(p, way, base + 8); log(f'chip register 0x{base + 8:08x} = 0x{code:04x}')
                if code >> 8 in (0x62, 0x25):
                    return way, code
            raise owl.Fail(f'chip number 0x{code:04x} is unknown')
        except owl.Fail as e:
            log(f'way {way}: {e}'); WAYS.append(WAYS.pop(0))         # next time start with another one
            p.read(4096, 0.05)
            log('in step again: ' + sync(p))
    raise owl.Fail('the chip number could not be read')


def own(path):
    if os.environ.get('SUDO_UID') and os.geteuid() == 0:
        os.chown(path, int(os.environ['SUDO_UID']), int(os.environ['SUDO_GID']))


def save(path, data):
    with open(path + '.tmp', 'wb') as f:
        f.write(data); f.flush(); os.fsync(f.fileno())
    os.replace(path + '.tmp', path); own(path)


def open_watch(opt):
    p = find(opt)
    try:
        way, code = identify(p)
        print(f'The chip says: 0x{code:04x} (way {way})', flush=True)
        if code != 0x6261:
            print('This is not an MT6261, so I stop here.'); sys.exit(2)
        log('step: watchdog off'); wr16(p, way, 0xA0030000, 0x2200)           # all of these are registers, not flash
        log('step: stay in download mode')
        wr16(p, way, 0xA0700A80, r16(p, way, 0xA0700A80) & ~0x10)
        wr16(p, way, 0xA0700A28, r16(p, way, 0xA0700A28) & 0x7FFF | 0x4000)
        log('step: show flash'); wr16(p, way, 0xA0510000, r16(p, way, 0xA0510000) | 2)
        return p, way
    except BaseException:
        os.close(p.fd); raise


def main():
    global OUT
    if '--name' in sys.argv[1:-1]:
        i = sys.argv.index('--name'); name = sys.argv[i + 1]; del sys.argv[i:i + 2]
        if not name.replace('-', '').replace('_', '').isalnum():
            print('The name may only have letters, numbers, - and _.'); return 1
        OUT = os.path.join(OUT, name)
    opt = {'port': None, 'wait': 600.0, 'plan': 'a'}
    if len(sys.argv) == 3 and sys.argv[1] == '--port':
        opt['port'] = sys.argv[2]
    elif len(sys.argv) > 1:
        print(__doc__); return 1
    final = os.path.join(OUT, 'firmware_original.bin')
    if os.path.exists(final):
        print(f'{final} exists already. I never overwrite a backup.'); return 1
    os.makedirs(OUT, exist_ok=True); own(OUT)
    log('=== start'); parts = [os.path.join(OUT, f'pass{n}.part') for n in (1, 2)]
    have = [bytearray(open(f, 'rb').read()) if os.path.exists(f) else bytearray() for f in parts]
    for h in have:
        del h[len(h) // BLOCK * BLOCK:]
    p, way, fails = None, 'd0', 0
    while len(have[0]) < SIZE or len(have[1]) < SIZE:
        n = 0 if len(have[0]) < SIZE else 1
        try:
            if p is None:
                p, way = open_watch(opt)
                log('step: first flash read'); first = rd(p, way, 0, BLOCK)
                if len(set(first[:4096])) < 3:
                    print('\nThe flash looks empty, so this way of reading does not work here. Nothing was changed. Please send me this output.'); return 2
                if have[0] and first != bytes(have[0][:BLOCK]):
                    print('\nThe start differs from the partial copy: another watch, or unreliable reading. Please send me this output.'); return 2
                print('Boot signature SF_BOOT:', 'found' if first.startswith(b'SF_BOOT') else f'not found, starts with {first[:16].hex()}')
            at = len(have[n]); have[n] += rd(p, way, at, BLOCK); save(parts[n], bytes(have[n])); fails = 0
            print(f'\r  copy {n + 1} of 2: {len(have[n]) * 100 // SIZE} %  ', end='', flush=True)
        except LOST as e:
            fails += 1
            if p is None and str(e).startswith(('No MediaTek', 'Please start')) or fails > 20:
                raise
            log(f'FAILED: {type(e).__name__}: {e}')
            print(f'\nStopped at: {e}. {len(have[n]) // 1024} KB of copy {n + 1} are safe. Leave the cable in: switch the watch on, then off again.', flush=True)
            if p:
                os.close(p.fd)
            p = None; time.sleep(0.5)
    a, b = map(bytes, have)
    bad = [i for i in range(0, SIZE, BLOCK) if a[i:i + BLOCK] != b[i:i + BLOCK]]
    if bad:
        print('\nThe two copies differ at: ' + ', '.join(hex(i) for i in bad) + '\nNOT a valid backup. Both copies are kept in ' + OUT); return 2
    save(final, a); digest = hashlib.sha256(a).hexdigest()
    save(final + '.sha256', f'{digest}  firmware_original.bin\n'.encode())
    print(f'\nBoth copies are identical. Saved {len(a)} bytes: {final}\nsha256 {digest}')
    for size in (0x400000, 0x800000):                        # last, because this may upset the chip
        try:
            if p is None: break
            if rd(p, way, size, 4096) == a[:4096]:
                print(f'Flash size: {size >> 20} MB' + (', so the backup is complete.' if size == SIZE else '. WARNING: the backup holds only the first 4 MB.')); break
        except LOST:
            print('Flash size: could not be checked.'); break
    else:
        print('Flash size: unclear, maybe larger than 4 MB. Please send me this output.')
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except owl.Fail as e:
        print(f'\n{e}'); sys.exit(2)
    except KeyboardInterrupt:
        print('\nStopped. Run the same command again to continue.'); sys.exit(130)
