#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Listening to an audiobook in the emulator. The finger opens the shelf, everything behind it are the real tasks of the original: its file system reads
from a made up chip (chip.py), its player decodes the MP3 file, and speaker.py takes the samples as numbers. Nothing is heard, no real book is needed: the two
books are those of the page (page/owl-books.js), folk songs and murmuring made by a program.

  python3 books.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER [--only NAME,NAME] [--rest 1]

--rest: how long the processor of the PC rests after each piece of work, as a part of it. 1 is half of the time"""
import array, base64, json, math, os, shutil, sys, time
from home import *
from chip import Chip
from speaker import Speaker
sys.path.insert(0, str(HERE.parents[1] / 'tools'))
import fat16

FOLDER = ('OWL', 'HOEREN')


def page_books():
    s = (HERE.parents[1] / 'page/owl-books.js').read_text(); b = json.loads(s[s.index('{'):s.rindex('}') + 1])
    return {FOLDER + tuple(k.split('\\')): base64.b64decode(v) for k, v in b.items()}
def make_chip(path, files):
    fat16.blank(path); f = fat16.File(path, True)
    if files: fat16.carry_out(fat16.Plan(fat16.Volume(f.read, f.blocks), files, when=1.7e9), f.write)
    f.close()
def crossings(a, at, n): return sum((a[i] < 0) != (a[i + 1] < 0) for i in range(at, at + n))


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True)), ('--only', dict(default='')), ('--rest', dict(type=float, default=1.0)))); image, brom, names = a.image[0].read_bytes(), a.brom.read_bytes(), names_of(a.nm); bad = []
    a.out.mkdir(exist_ok=True); files = page_books(); img = a.out / 'books.img'; make_chip(img, files); make_chip(a.out / 'empty.img', {})
    def say(*x): print(*x, flush=True)
    def check(t, ok, more=''): say(('  good  ' if ok else '  BAD   ') + t, more); ok or bad.append(t)
    inner = Machine.tick
    def calm(s, n=1):
        while n > 0: t = time.time(); inner(s, min(n, 8)); n -= 8; time.sleep(min(.05, (time.time() - t) * a.rest))
    Machine.tick = calm
    Watch.same_picture = lambda s: s.rd(names['sheets'] if 'sheets' in names else names['glass'], 240 * 284 * 2) == bytes(s.glass)

    def new(chip=img, before=None):
        w = Watch(image, brom, names); w.exceptions = True; w.c = Chip(w, chip); before and before(w.c); w.start(); w.tick(150)
        if w.screen() == ALARM: w.tap(45, 267); w.tick(60)
        w.stub(0x10408C6C, 0); w.mmi(0x1042E5C0); w.mmi(0x1042E540, 0); w.tick(60); assert w.screen() == OWL
        w.g = lambda n, k=0: w.r32(names[n] + 4 * k); w.s = Speaker(w); return w
    def seconds(w, n): w.tick(round(n * 1e6 / TICK_US))
    def home(w):
        while w.g('screen'): w.press()
    def shelf(w): home(w); w.menu(); w.tap(180, 202); w.tick(10); w.tap(40, 60); w.tick(10); assert w.g('screen') == 70, w.g('screen')
    def book(w, n): shelf(w); w.tap(60, 60 if not n else 170); w.tick(30)
    def file(w): b = w.g('hb'); d = w.r32(b + w.r32(b + 20) + 32 * w.g('hbook') + 4); return f'{w.text(b + d, 9)}/{w.g("hpiece") + 1:03d}.MP3'
    def ready(w):
        for i in range(60):
            if w.g('b_state') == 2: return i / 10
            seconds(w, .1)
    hpos = lambda w: w.g('hpos')
    def moves(w, secs=1.5): n = len(w.s.heard); seconds(w, secs); return (len(w.s.heard) - n) / max(1, w.s.rate)
    def key(w): return w.r32(w.g('hb') + w.r32(w.g('hb') + 20) + 32 * w.g('hbook') + 8)
    def saved(w):                                                                    # both files with places, looked at from outside
        out = []; f = fat16.Volume(lambda q, n=1: b''.join(w.c.block(q + i) for i in range(n)), w.c.blocks)
        for n in ('ORTE.A', 'ORTE.B'):
            if FOLDER + (n,) in f.files: d = f.content(FOLDER + (n,)); at = names['hv']; out.append((struct.unpack_from('<I', d, 4)[0], d))
        return sorted(out), f
    def place_in(d, k):
        for i in range(24, len(d) - 8, 8):
            x, sec = struct.unpack_from('<II', d, i - 4)
            if x == k: return sec

    def plays():
        w = new(); t = ready(w); check('the list is read', t is not None and w.r32(w.g('hb') + 16) == 2, f'{t} s later'); shelf(w); w.png(a.out / 'books_shelf.png'); t = w.ticks; w.tap(60, 60)
        for _ in range(300):
            if w.s.starts and w.s.starts[-1][0] > t: break
            w.tick(2)
        check('a tap on the picture: it plays', w.g('b_on') == 1 and w.s.starts[-1][0] > t, f'after {(w.s.starts[-1][0] - t) * TICK_US / 1e6:.2f} s, {file(w)}'); at = w.s.starts[-1][1]; w.png(a.out / 'books_player.png')
        seconds(w, 6); h = w.s.heard[at:]; r = decoded(files[FOLDER + ('SPIEL331', '001.MP3')]) if file(w) == 'SPIEL331/001.MP3' else None
        if r:                                                                        # the original puts a filter for its speaker over it, so the shape differs, but not the notes
            d = min(sum(abs(crossings(h, q + k, 2000) - crossings(r, q, 2000)) for q in range(2000, 90000, 8000)) for k in range(0, 60, 12)); check('the right sound at the right time: number of crossings of the zero line in 11 pieces', d <= 22, f'{d} of {sum(crossings(r, q, 2000) for q in range(2000, 90000, 8000))} differ')
        else: say('  (no ffmpeg: the sound itself is not compared)')
        real = (len(w.s.heard) - at) * 1000 / w.s.rate; check('the place that the core knows', real - 1700 < hpos(w) < real + 300, f'{hpos(w)} ms, heard {real:.0f} ms'); check('the loudness goes to the original', w.g('b_loud') == w.mmi(names['os_hear_volume']), w.g('b_loud'))
    def decoded(d):
        exe = shutil.which('ffmpeg') or next((str(p) for p in Path(os.environ.get('OWL_TOOLS', '/nowhere')).glob('ffm/imageio_ffmpeg/binaries/ffmpeg-*')), None)
        if not exe: return None
        import subprocess
        x = array.array('h'); x.frombytes(subprocess.run([exe, '-v', 'error', '-f', 'mp3', '-i', '-', '-f', 's16le', '-ac', '1', '-'], input=d, capture_output=True).stdout); return x

    def places():
        w = new(); ready(w); book(w, 0); seconds(w, 12); p = hpos(w); w.tap(120, 179); w.tick(30); check('pause: quiet', w.g('b_on') == 0 and moves(w) == 0); s, f = saved(w); check('the place is on the chip', len(s) >= 1 and abs(place_in(s[-1][1], key(w)) * 1000 - p) < 2000, f'{len(s)} files, {place_in(s[-1][1], key(w))} s'); check('the file system is still clean', f.tables[0] == f.tables[1])
        w.tap(120, 179); w.tick(60); check('on again: five seconds earlier', w.g('b_on') == 1 and p - 5500 < w.g('hfrom') < p - 4500, f'{w.g("hfrom")} of {p} ms'); seconds(w, 2); check('the original really begins there', w.g('hfrom') < hpos(w) < w.g('hfrom') + 3200, hpos(w))
        book(w, 1); seconds(w, 11); q = hpos(w); k = key(w); w.tap(120, 179); w.tick(40); new_ = dict(w.c.new)
        w = new(before=lambda c: c.new.update(new_)); ready(w); check('after switching off and on: the same book', w.g('hbook') < 2 and key(w) == k); book(w, w.g('hbook')); check('and its place', q - 7000 < w.g('hfrom') < q - 3000 and w.g('b_on') == 1, f'{w.g("hfrom")} of {q} ms'); book(w, 1 - w.g('hbook')); check('the other book has its own', p - 8000 < w.g('hfrom') < p, f'{w.g("hfrom")} of {p} ms')
        s, _ = saved(w); check('two copies, written in turns', len(s) == 2 and s[1][0] > s[0][0], [x[0] for x in s]); w.tap(120, 179); w.tick(40); s, f = saved(w); newest = max(s)[0]
        def spoil(c): c.new.update(w.c.new); [c.spoil(b[0], lambda x: x.__setitem__(40, x[40] ^ 1)) for n in ('ORTE.A', 'ORTE.B') for b in [c.find('\\'.join(FOLDER + (n,)))[0]] if struct.unpack_from('<I', c.block(b[0]), 4)[0] == newest]
        v = new(before=spoil); ready(v); check('the newest copy is damaged: the older one counts', v.g('hbook') < 2 and v.g('b_loaded') == 1 and v.r32(names['hv'] + 4) >= newest - 1, v.r32(names['hv'] + 4))
    def files_():
        w = new(); ready(w); book(w, 0); n = w.g('hpiece'); w.tap(204, 179); w.tick(120); check('30 seconds on: another file', w.g('hpiece') >= n and w.g('b_on') == 1, (file(w), hpos(w))); n, l = w.g('hpiece'), None
        b = w.g('hb'); l = w.r32(b + w.r32(b + 36) + 4 * (w.r32(b + w.r32(b + 20) + 32 * w.g('hbook') + 20) + n)); left = (l - hpos(w)) / 1000; m = len(w.s.heard); seconds(w, left + 1.5); check('at the end of a file the next one follows by itself', w.g('hpiece') == n + 1 and w.g('b_on') == 1, file(w))
        h = w.s.heard[m:]; quiet = most = 0
        for x in h: quiet = quiet + 1 if abs(x) < 3 else 0; most = max(most, quiet)
        gap = (w.s.starts[-1][0], len(w.s.starts)); say(f'  between the two files: {most / w.s.rate:.2f} s of silence, {gap[1]} starts of the speaker'); check('the gap is short', most / w.s.rate < 1.6)
    def dark():
        w = new(); ready(w); book(w, 0); light = lambda: w.r8(w.r32(0xF008C92C) + 3)
        for _ in range(80):
            if not light(): break
            w.tick(100)
        check('the glass gets dark by itself', light() == 0); p = w.g('hpiece') * 10 ** 6 + hpos(w); x = moves(w, 8); check('the book goes on in the dark', x > 7.5, f'{x:.1f} s of sound in 8 s'); check('and the place is known', w.g('hpiece') * 10 ** 6 + hpos(w) >= p + 4000 or w.g('hpiece') * 10 ** 6 > p)
        w.mmi(0x1037A548, 1); w.tick(100); check('light: the clock with the sign', w.g('screen') == 0 and w.same_picture(), (w.g('screen'), w.same_picture())); w.png(a.out / 'books_clock.png'); w.tap(25, 202); w.tick(10); check('the sign leads back', w.g('screen') == 71)
    def covered():
        w = new(); ready(w); book(w, 0); seconds(w, 7); p = hpos(w); w.mmi(0x1042B084); w.tick(60); check('covered by the original: quiet', w.screen() != OWL and moves(w) == 0 and w.g('b_on') == 0); s, _ = saved(w); check('the place is on the chip', abs(place_in(max(s)[1], key(w)) * 1000 - p) < 2500)
        w.mmi(0x100893B4, 0x8ABA); w.tick(100); check('back: it goes on, five seconds earlier', w.screen() == OWL and w.g('b_on') == 1 and p - 7000 < w.g('hfrom') < p - 3000, f'{w.g("hfrom")} of {p} ms'); check('and is heard', moves(w) > 1.3)
        n = len(w.s.heard); w.mmi(0x10378708); w.tick(60); check('somebody else has stopped the speaker', w.g('b_on') == 0); seconds(w, 4.5); check('three seconds later it goes on by itself', w.g('b_on') == 1 and moves(w) > 1.3)
        w.button_down(); w.tick(541); w.button_long(); w.tick(400); w.button_up(); w.tick(14); check('our own page: quiet', w.g('b_on') == 0); w.tap(120, 87); w.tick(60); check('"Weiter": it goes on', w.g('b_on') == 1)
    def bell():
        """the timer rings while a book plays"""
        w = new(); ready(w); book(w, 0); seconds(w, 7); p = hpos(w); rung = []; w.at(0x103A9ABC, lambda: rung.append((w.ticks, len(w.s.heard), w.arg(3))))
        w.w32(names['timer_len'], 60000); w.w32(names['timer_end'], w.mmi(0x103350F4) + 300); w.w32(names['timer_on'], 1); seconds(w, 7); check('the timer rings, the book is quiet', w.g('b_on') == 0 and len(rung) >= 2, f'{len(rung)} strokes of the bell in 7 s'); check('the bell is played once each time, not for ever', all(x[2] == 2 for x in rung))
        if len(rung) > 1:
            h = w.s.heard[rung[0][1]:rung[1][1]]; k = max((i for i, x in enumerate(h) if abs(x) > 30), default=0) / max(1, w.s.rate); check('it is heard, and quiet before the next stroke', .9 < k < 1.9, f'{k:.2f} s of sound, loudest {max(map(abs, h))}')
        w.tap(120, 220); w.tick(80); check('switched off: the book goes on, five seconds earlier', w.g('b_on') == 1 and p - 7000 < w.g('hfrom') < p + 500, f'{w.g("hfrom")} of {p} ms'); check('and is heard', moves(w) > 1.3)
    def gone():
        w = new(a.out / 'empty.img'); seconds(w, 2); shelf(w); w.png(a.out / 'books_none.png'); check('no folder: an empty shelf, nothing else', w.g('hb') == 0 and w.same_picture()); n = len(w.c.log); seconds(w, 10); check('and the chip is left alone', len(w.c.log) - n < 40, len(w.c.log) - n)
        w = new(); ready(w); book(w, 0); seconds(w, 3); w.c.gone = True; seconds(w, 20); w.mmi(0x1037A548, 1); w.tick(100); w.png(a.out / 'books_gone.png'); check('the chip goes away while it plays: quiet, no fault', w.g('b_on') == 0 and w.screen() == OWL and w.same_picture(), dict(on=w.g('b_on'), state=w.g('b_state'), picture=w.same_picture(), error=w.g('herr'), page=w.g('screen'))); w.c.gone = False; seconds(w, 40); check('it is back: the books too', w.g('b_state') == 2, w.g('b_state'))
    def damaged():
        def cut(c): b, (q, o, _), _ = c.find('\\'.join(FOLDER + ('SPIEL331', '001.MP3'))); c.spoil(q, lambda x: x.__setitem__(o, 0xE5))
        w = new(before=cut); ready(w); book(w, 0); w.tick(60); check('a file is missing: the player says so', w.g('herr') == 1 and w.g('b_on') == 0 and w.same_picture()); w.png(a.out / 'books_missing.png')
        import random; r = random.Random(5)
        def noise(c): b, _, _ = c.find('\\'.join(FOLDER + ('SPIEL331', '001.MP3'))); [c.spoil(q, lambda x: x.__setitem__(slice(0, 512), r.randbytes(512))) for q in b[:120]]
        w = new(before=noise); ready(w); book(w, 0); seconds(w, 25); w.mmi(0x1037A548, 1); w.tick(100); w.png(a.out / 'books_noise.png'); check('a file full of nonsense: no fault, and the page still works', w.screen() == OWL and w.same_picture(), f'plays {w.g("b_on")}, says so {w.g("herr")}, picture {w.same_picture()}'); home(w); check('button', w.g('screen') == 0)
        def list_(c): b, _, _ = c.find('\\'.join(FOLDER + ('LISTE.BIN',))); c.spoil(b[3], lambda x: x.__setitem__(7, x[7] ^ 4))
        w = new(before=list_); seconds(w, 2); check('a damaged list is refused', w.g('hb') == 0 and w.g('b_state') == 3)
    def computer():
        w = new(); ready(w); book(w, 0); seconds(w, 3); st = w.r32(0xF008E50C); old = w.r8(st + 5); w.uc.mem_write(st + 5, b'\7'); seconds(w, 2.5); check('a PC takes the chip: quiet, the shelf is empty', w.g('b_on') == 0 and w.g('hb') == 0, w.mmi(0x10367364)); n = len(w.c.log); seconds(w, 5); check('nothing is opened meanwhile', len(w.c.log) == n)
        w.uc.mem_write(st + 5, bytes([old])); seconds(w, 3); check('given back: the list is read again', w.g('b_state') == 2 and w.g('hb') != 0); check('and nothing starts by itself', w.g('b_on') == 0)
    def wild():
        import random; r = random.Random(7); w = new(); ready(w); n = on = 0
        for i in range(260):
            k = r.randrange(20)
            if k < 11: w.tap(r.randrange(240), r.randrange(284), 4)
            elif k < 14: w.press(r.randrange(5, 60))
            elif k == 14 and w.screen() == OWL: w.mmi(0x1042B084); w.tick(r.randrange(60)); w.mmi(0x100893B4, 0x8ABA)
            elif k == 15: w.mmi(0x10378708)
            elif k == 16: home(w) if w.screen() == OWL and i % 3 == 0 else None
            elif k == 17 and w.g('screen') == 0 and w.screen() == OWL: book(w, r.randrange(2)) if not w.g('is_dark') else None
            else: w.tick(r.randrange(200))
            if w.screen() != OWL: w.mmi(0x1037A460); w.tick(30); w.mmi(0x1042E540, 0); w.tick(60)
            on += w.g('b_on'); n += 1
        check('used without sense: no fault, picture right', w.screen() == OWL and w.same_picture(), f'{n} steps, it played in {on}, {len(w.s.heard) / max(1, w.s.rate):.0f} s of sound, longest function {w.r32(names["longest"]) * 1000 // 32768} ms by the clock of the emulator'); _, f = saved(w); check('the file system is clean, all files of the books are as before', all(f.content(p) == d for p, d in files.items()))
    tests = dict(plays=plays, places=places, files=files_, dark=dark, covered=covered, bell=bell, gone=gone, damaged=damaged, computer=computer, wild=wild)
    for n, f in tests.items():
        if a.only and n not in a.only.split(','): continue
        say(n)
        try: f()
        except Exception as x: check(f'{n} came to its end', False, repr(x)[:300])
    say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__':
    sys.exit(main())
