#!/usr/bin/env python3
"""Tests linux/installer from the first to the last question, with the pretend watches of test_flash and fake_writer.py. No real watch is needed, but the private
images and backups of the project are: they are only read, everything is written below FOLDER.

  BROM=brom.bin python3 test_installer.py FOLDER PROJECT [NAME ...]        PROJECT: the folder with backup/images"""
import glob, os, pty, signal, subprocess, sys, threading, time, tty
HERE = os.path.dirname(os.path.realpath(__file__)); sys.dont_write_bytecode = True
OUT, REAL, only = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), sys.argv[3:]; os.makedirs(OUT, exist_ok=True)
sys.path[:0] = [HERE, HERE + '/test_flash']
sys.argv = ['test_buecher.py', OUT, '-']                                     # only its functions, none of its tests
from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader
_l = SourceFileLoader('test_buecher', HERE + '/test_buecher.py'); tb = module_from_spec(spec_from_loader('test_buecher', _l))
try: _l.exec_module(tb)
except SystemExit: pass                                                      # it ends itself after its (no) tests
from t_restore import Watch, Nor
TOP, ROM, FILES, SEC = OUT + '/project', 0xA000, 0x3D5000, 0x1000; bad = []
NEW, OLD = 'mvp7_home.bin', 'mvp5_neu_home.bin'


def check(t, ok, more=''): print(('  good  ' if ok else '  BAD   ') + t, more, flush=True); ok or bad.append(t)
def read(p): return open(p, 'rb').read()


def prepare():
    """a project of our own: the real images as links, two small made up books"""
    for d in ('images', 'uhr2'): os.makedirs(f'{TOP}/backup/{d}', exist_ok=True)
    for f in glob.glob(REAL + '/backup/images/*.bin*') + glob.glob(REAL + '/backup/firmware_original.bin*') + glob.glob(REAL + '/backup/uhr2/firmware_original.bin*'):
        t = TOP + f[len(REAL):]; os.path.lexists(t) or os.symlink(f, t)
    tb.make_books(TOP + '/hoerbuch')


def go(flash, answers, *words, chip=None, stop=None, **watch):
    """one run of the installer. flash: what is in the watch. stop: Ctrl+C as soon as this was said. Gives result, text, flash chip"""
    nor = Nor(flash, jid=0xEF4016); w = Watch(nor, **watch); m, sl = pty.openpty(); tty.setraw(m); tty.setraw(sl)
    def serve():
        try: w.serve(m)
        except Exception as e: w.res = repr(e)
        finally:
            try: os.close(m)
            except OSError: pass
    threading.Thread(target=serve, daemon=True).start(); port, f = 'none', None
    if chip: f = subprocess.Popen([*tb.CALM, sys.executable, HERE + '/fake_writer.py', chip], stdout=subprocess.PIPE, text=True); port = f.stdout.readline().strip()
    p = subprocess.Popen([*tb.CALM, sys.executable, HERE + '/../installer', *words, '--project', TOP, '--ports', f'{os.ttyname(sl)},{port}'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, start_new_session=True)
    try:
        o = ''
        if stop:                                                             # like the terminal: everybody in the group gets it
            p.stdin.write(answers); p.stdin.flush(); answers = None
            while stop not in o and (c := os.read(p.stdout.fileno(), 4096)): o += c.decode()
            os.killpg(p.pid, signal.SIGINT)
        o += p.communicate(answers, timeout=280)[0]
    finally:
        p.kill(); os.close(sl)
        if f: f.terminate(); f.wait()
    open(f'{OUT}/last.txt', 'w').write(o); return p.returncode, o, nor


def watch_with(name, second=False):
    """what is in a watch: an image in the program, bootloaders and file system of the first or the second one"""
    d, b = read(f'{REAL}/backup/images/{name}') if '/' not in name else read(f'{REAL}/{name}'), read(REAL + ('/backup/uhr2' if second else '/backup') + '/firmware_original.bin')
    return b[:ROM] + d[ROM:FILES] + b[FILES:]


def whole(nor, before, new):
    d = bytes(nor.d); return d[:ROM] == before[:ROM] and d[ROM:FILES] == new[ROM:FILES] and d[FILES:] == before[FILES:] and not nor.bad
def untouched(nor, before): return bytes(nor.d) == before and nor.er == nor.pp == 0


def everything():
    before, new = watch_with(OLD, True), read(f'{REAL}/backup/images/{NEW}'); chip = tb.fresh('installer'); old = tb.look(chip)[1]
    r, o, n = go(before, 'ja\nja\n', chip=chip); check('second watch: ends well', r == 0 and 'FINISHED' in o, r); check('second watch: the software is right, bootloaders and IMEI area as before', whole(n, before, new), f'{n.er} pieces erased, empty ones need none')
    names = [d for d in os.listdir(TOP + '/hoerbuch') if os.path.isdir(f'{TOP}/hoerbuch/{d}')]; tb.right(chip, old, TOP + '/hoerbuch', names, 'books'); check('two questions, not more', o.count('>>>') - o.count('>>> WATCH') == 2)
    r, o, n = go(bytes(n.d), 'ja\n', chip=chip); check('the same once more: nothing is written', r == 0 and n.er == 0 and 'in the watch already' in o, r); bad.extend(tb.bad)
def original():
    for second in (False, True):
        before = watch_with('backup/firmware_original.bin', second); r, o, n = go(before, 'ja\n', 'software'); check(f'watch {second + 1} with the original software', r == 0 and whole(n, before, read(f'{REAL}/backup/images/{NEW}')), f'{n.er} pieces erased, empty ones need none')
def no():
    before = watch_with(OLD); r, o, n = go(before, 'nein\n'); check('"nein": nothing is written, no books', r == 2 and untouched(n, before) and '4. The audiobooks' not in o)
    r, o, n = go(before, ''); check('no answer at all: nothing is written', r == 2 and untouched(n, before))
    r, o, n = go(before, 'ja\nnein\n'); check('the watch does not look right: no books', r == 2 and '4. The audiobooks' not in o and 'describe what you see' in o)
def unknown():
    b = bytearray(watch_with(OLD)); new = read(f'{REAL}/backup/images/{NEW}'); a = next(a for a in range(0x300000, FILES, SEC) if all(read(f)[a:a + SEC] == new[a:a + SEC] for f in glob.glob(REAL + '/backup/images/*.bin')))
    b[a] ^= 1; r, o, n = go(bytes(b), 'ja\nja\n'); check('an unknown program: refused, whatever is typed', r == 2 and untouched(n, bytes(b)) and 'STOP: ' in o)
    b = bytearray(watch_with(OLD)); b[0x3000] ^= 1; r, o, n = go(bytes(b), 'ja\nja\n'); check('an unknown bootloader: refused', r == 2 and untouched(n, bytes(b)) and 'STOP: ' in o)
def power():
    before = watch_with(OLD); r, o, n = go(before, 'ja\nja\n', adc=600); check('battery too low: refused', r == 2 and untouched(n, before) and 'charge the watch' in o)
def broken_off():
    before, new = watch_with(OLD), read(f'{REAL}/backup/images/{NEW}'); r, o, n = go(before, 'ja\nja\n', lost=('step', 400)); half = bytes(n.d); left = sum(half[a:a + SEC] != new[a:a + SEC] for a in range(ROM, FILES, SEC))
    check('cable pulled while writing: says so', r == 2 and 'NOT FINISHED' in o and 0 < left < 90, f'{left} pieces left')
    r, o, n = go(half, 'ja\n', 'software'); check('the same command again finishes the work', r == 0 and 'broken off' in o and whole(n, before, new), f'{n.er} pieces erased, empty ones need none')
def stopped():
    before, new = watch_with(OLD), read(f'{REAL}/backup/images/{NEW}'); r, o, n = go(before, 'ja\nja\n', stop='written 9 of'); half = bytes(n.d)
    check('Ctrl+C while writing: ends in order, no books', r in (2, 130) and 'start the same command again' in o and '4. The audiobooks' not in o and half != before, r)
    r, o, n = go(half, 'ja\n', 'software'); check('the same command again finishes the work', r == 0 and whole(n, before, new), f'{n.er} pieces erased')
def unsafe():
    before = watch_with(OLD); r, o, n = go(before, 'ja\nja\n', '--image', f'{REAL}/backup/images/{OLD}'); check('an image with unwanted functions: refused before the watch is asked', r == 2 and untouched(n, before) and 'still active' in o and 'WATCH CONNECTED' not in o)


prepare(); t0 = time.time()
for f in (no, everything, original, unknown, power, broken_off, stopped, unsafe):
    if not only or f.__name__ in only: t = time.time(); print(f.__name__, flush=True); f(); print(f'        {time.time() - t:.0f} s', flush=True)
print(f'\n{len(bad)} bad, {time.time() - t0:.0f} s'); sys.exit(1 if bad else 0)
