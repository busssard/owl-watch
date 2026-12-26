#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Watch faces from the pictures on the storage chip: read by the file system of the original from a copy of the chip (chip.py), then with everything
that can go wrong with a chip.

  python3 faces.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --chip chip.img --out FOLDER [--only NAME]"""
import sys
from home import *
from chip import Chip


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True)), ('--chip', dict(type=Path, required=True)), ('--only', dict(default='')))); image, brom, names = a.image[0].read_bytes(), a.brom.read_bytes(), names_of(a.nm); bad = []

    def say(*x): print(*x, flush=True)
    def check(t, ok, more=''): say(('  good  ' if ok else '  BAD   ') + t, more); ok or bad.append(t)
    def new(chip=True, before=None, measure=False):
        w = Watch(image, brom, names); w.exceptions = True; w.c = Chip(w, a.chip) if chip else None
        if before: before(w.c)
        w.start(); w.tick(150)
        if w.screen() == ALARM: w.tap(45, 267); w.tick(60)
        w.stub(0x10408C6C, 0); w.mmi(0x1042E5C0); measure and w.measure(HANDLERS); w.mmi(0x1042E540, 0); w.tick(60); assert w.screen() == OWL; return w
    g = lambda w, n: w.r32(names[n]); view = lambda w: g(w, 'fview'); place = lambda w, n: [w.r32(names['pic_n']), w.r32(names['pic_n'] + 4)].index(n)
    face = lambda w: w.r8(names['sv'] + w.face_at)
    def page(w):
        while g(w, 'screen'): w.press()
        w.menu(); w.tap(180, 202); w.tap(200, 232); w.tap(120, 182); w.tick(4)
    def home(w):
        while g(w, 'screen'): w.press()
        w.tick(10)
    def left(w): w.tap(26, 262, 6)
    def path(n):                                                                    # the same order as in the program, made here once more
        for d, m in (('WatchFace', 10), ('WatchFace_T47A', 11), ('WatchFace_T47A_UI2', 11)):
            for k in ('analog', 'digit'):
                if n < m: return f'JH_Y36T47\\{d}\\{k}\\{sorted(f"{k}{i}.ABM" for i in range(1, m + 1))[n]}'
                n -= m
    def data(w, n): b, _, size = w.c.find(path(n)); return b''.join(w.c.block(q) for q in b)[:size]
    def wait(w, n, ticks=400):
        for i in range(ticks):
            if n in (g(w, 'pic_n'), w.r32(names['pic_n'] + 4)): w.tick(40); return i
            w.tick()
        return None
    def slow(w, per_block):
        """each block takes so many µs, by the clock of the chip as our program sees it (the original would lose its timers if this clock jumped)"""
        read, clock = w.c.read, w.reads[0xA0180104]; w.looks = {}; w.extra = 0
        def r(d, first, n, to): w.extra += per_block * n; w.looks[w.ticks] = w.looks.get(w.ticks, 0) + per_block * n; return read(d, first, n, to)
        w.c.read = r; w.reads[0xA0180104] = lambda n: clock(n) + (w.extra * 32768 // 1000000 if 0x10187000 <= w.pc < 0x101B4000 or 0x100FACE0 <= w.pc < 0x1010C97C else 0) & 0xFFFFFFFF

    def all_():
        w = new(); page(w); check('page of the faces', g(w, 'screen') != 0 and view(w) == 0); check('all 64 pictures are there', [w.r32(names['pic_there'] + 4 * i) for i in (0, 1)] == [0xFFFFFFFF] * 2); same = pictures = 0; longest = 0
        slow(w, 500)                                                                # 1 MB in a second
        for n in range(63, -1, -1):
            left(w); t = wait(w, n); d = data(w, n)
            if t is None or view(w) != 12 + n: check(f'picture {n + 1}', False, (t, view(w))); break
            longest = max(longest, t); k = place(w, n); same += w.rd(names['pic_two'] + k * 73728, len(d)) == d; pictures += w.same_picture()
            if n % 8 == 5: w.png(a.out / f'face_{n + 1:02d}.png')
        check('all 64 files arrive byte for byte, glass and program show the same', same == pictures == 64, (same, pictures)); check('with 1 MB a second: longest wait', longest < 120, f'{longest * 4.615:.0f} ms, one look at most {max(w.looks.values()) / 1000:.0f} ms, {len(w.looks)} looks for 64 pictures'); check('no look longer than 50 ms', max(w.looks.values()) < 50000)
        w.tap(26, 262); check('then the built in ones', view(w) == 9)

    def choose():
        w = new(); page(w); left(w); wait(w, 63); w.tap(120, 262); w.tick(20); w.png(a.out / 'home_64.png'); check('chosen: home shows picture 64', g(w, 'screen') == 0 and w.same_picture() and g(w, 'whole') == 1); one = bytes(w.glass)
        w.tick(1500); check('a quarter of a minute later', w.same_picture())
        page(w); check('the page opens with it', view(w) == 75); left(w); wait(w, 62); w.tap(120, 262); w.tick(10); check('only once a day', g(w, 'screen') != 0); home(w); w.tick(20); check('home still has it, nothing is read again', g(w, 'screen') == 0 and w.same_picture() and g(w, 'whole') == 1)
        w.mmi(0x1042B084); w.tick(60); w.mmi(0x100893B4, 0x8ABA); w.tick(40); check('covered and back: picture 64', w.screen() == OWL and w.same_picture() and g(w, 'whole') == 1)
        light = lambda: w.r8(w.r32(0xF008C92C) + 3)
        for _ in range(100):
            if not light(): break
            w.tick(100)
        w.tick(400); n = len(w.c.log); w.tick(2000); check('dark: the chip is left alone', light() == 0 and len(w.c.log) == n); seen = []; w.on_picture = lambda: seen.append(bytes(w.glass)); w.mmi(0x1037A548, 1); w.tick(200); w.on_picture = None
        check('light: picture 64 at once', w.same_picture() and g(w, 'whole') == 1 and all(x == bytes(w.glass) for x in seen), f'{len(seen)} pictures')
        w.button_down(); w.tick(541); w.button_long(); w.tick(400); w.button_up(); w.tick(14); w.png(a.out / 'our_page.png'); w.tap(120, 87); w.tick(20); check('our own page and "Weiter": picture 64', w.same_picture() and g(w, 'whole') == 1 and g(w, 'page') == 0)
        w.button_down(); w.tick(541); w.button_long(); w.tick(400); w.button_up(); w.tick(14); w.tap(120, 145); w.tick(60); gone = w.screen() != OWL; w.mmi(0x1042E540, 0); w.tick(40); check('left and opened again: picture 64', gone and w.same_picture() and g(w, 'whole') == 1); w.png(a.out / 'again_64.png')

    def in_between():
        """the chip is slow and something happens while a file is half read"""
        w = new(); slow(w, 5000); page(w)
        def half(): left(w); [w.tick() for _ in range(60) if not (g(w, 'pic_now') < 64 and g(w, 'pic_at') > 0)]; return g(w, 'pic_at')
        n = half(); check('half read', 0 < n < 60000 and g(w, 'pic_now') == 63, n); w.mmi(0x1042B084); w.tick(60); m = len(w.c.log); w.tick(400); check('covered: nothing is read', len(w.c.log) == m); w.mmi(0x100893B4, 0x8ABA); w.tick(20); check('back: it goes on', wait(w, 63) is not None and w.same_picture())
        n = half(); home(w); w.tick(60); check('left with the button', g(w, 'screen') == 0 and w.same_picture()); page(w); check('again', view(w) == 0); left(w); left(w); left(w); check('pressed on without waiting: the last one comes', wait(w, 61) is not None and view(w) == 73)
        n = half(); w.mmi(0x103FA5E8 & ~1); w.tick(100); m = len(w.c.log); w.tick(1500); check('dark in the middle: nothing is read', len(w.c.log) == m); w.mmi(0x1037A548, 1); w.tick(100); check('light: the clock', w.screen() == OWL and g(w, 'screen') == 0 and w.same_picture())
        page(w); half(); w.mmi(0x1037A460); w.tick(60); check('"go home" of the original in the middle', w.screen() != OWL); w.mmi(0x1042E540, 0); w.tick(100); check('open again', w.screen() == OWL and w.same_picture()); page(w); left(w); check('and the pictures work', wait(w, 63) is not None)
        handles = [w.mmi(0x1008C9CC, ROOM + 0x300, 0x100) for _ in range(1)] if w.uc.mem_write(ROOM + 0x300, ('e:\\' + path(3)).encode('utf-16le') + b'\0\0') is None else []; check('no file was left open: a new one still opens', 0 < handles[0] < 1 << 31, hex(handles[0])); w.mmi(0x1008D2BC, handles[0])

    def only_own(w, what):
        page(w); left(w); w.tick(100); check(f'{what}: only the built in faces', view(w) == 9 and w.same_picture(), view(w)); w.tap(214, 240); w.tick(20); check(f'{what}: classic', view(w) == 0 and w.same_picture())
    def no_chip():
        """nothing answers at all: the real driver of the original against empty registers"""
        w = new(chip=False); t = w.ticks; only_own(w, 'no chip'); w.tick(15000); w.mmi(0x1037A548, 1); w.tick(100); check('a minute later', w.screen() == OWL and w.same_picture()); check('longest function', w.r32(names['longest']) * 1000 // 32768 < 1000, f"{w.r32(names['longest']) * 1000 // 32768} ms by the clock of the emulator")
    def gone():
        w = new(before=lambda c: setattr(c, 'gone', True)); only_own(w, 'chip says no')
        w = new(); page(w); left(w); wait(w, 63); w.tap(120, 262); w.tick(20); w.c.gone = True; w.tick(3000); check('chip goes away: the picture in memory stays', g(w, 'whole') == 1 and w.same_picture()); page(w); left(w); w.tick(60); check('but no other one comes', view(w) < 12, view(w)); home(w); w.tick(20); check('home: the classic one', g(w, 'screen') == 0 and g(w, 'whole') == 0 and w.same_picture()); w.png(a.out / 'gone.png')
        w.c.gone = False; back = None
        for i in range(200):
            w.mmi(0x1037A548, 1); w.tick(100)
            if g(w, 'whole') == 1: back = i; break
        check('chip is back: the picture comes back by itself', back is not None and w.same_picture(), f'{(back or 0) * 0.46:.0f} s')
    def missing():
        def one(c): b, (q, o, _), _ = c.find(path(62)); c.spoil(q, lambda b: b.__setitem__(o, 0xE5))
        w = new(before=one); page(w); left(w); wait(w, 63); left(w); check('a missing file: the one before it comes', wait(w, 61) is not None and view(w) == 73, view(w)); w.tap(214, 262); w.tick(60); check('and forward again', view(w) == 75, view(w))
        def folder(c):
            for d in ('WatchFace', 'WatchFace_T47A', 'WatchFace_T47A_UI2'): _, (q, o, _), _ = c.find('JH_Y36T47\\' + d); c.spoil(q, lambda b: b.__setitem__(slice(o, o + 32), b'\xE5' * 32))
        w = new(before=folder); only_own(w, 'watch without the folders'); n = len(w.c.log); w.tick(14000); check('and it does not ask again', len(w.c.log) == n)
    def broken_read():
        for error in (-101, -57, -1, 1):
            w = new(); blocks, _, _ = w.c.find(path(62)); page(w); left(w); wait(w, 63); w.tap(120, 262); w.tick(10); page(w); w.c.fail = lambda first, n: error if first <= blocks[40] < first + n else 0
            left(w); w.tick(80); check(f'read error {error} in the middle of a file: the next one comes', view(w) == 73 and wait(w, 61) is not None and w.same_picture(), view(w)); home(w); w.tick(10); check('home is still picture 64', g(w, 'whole') == 1 and w.same_picture())
        w = new(); page(w); left(w); wait(w, 63); w.tap(120, 262); w.tick(10); blocks, _, _ = w.c.find(path(63)); page(w); left(w); left(w); wait(w, 61); w.c.fail = lambda first, n: -101; w.tap(26, 262); w.tick(200); check('nothing can be read any more', view(w) < 12 and w.same_picture(), view(w))
    def damaged():
        import random; r = random.Random(3)
        def spoil(c):
            for n in (63, 62, 61, 60): b, _, _ = c.find(path(n)); c.spoil(b[0 if n & 1 else 5], lambda x: x.__setitem__(slice(0, 512), bytes(r.randrange(256) for _ in range(512))))
        w = new(before=spoil); page(w); left(w); w.tick(200); n = view(w) - 12; check('damaged files are passed over or shown, never a fault', 58 < n < 64 and w.same_picture(), n + 1); w.png(a.out / 'damaged.png')
    def ill():
        w = new(); page(w); left(w); wait(w, 63); slow(w, 400000); left(w); w.tick(100); check('a chip that needs seconds is left alone', g(w, 'pic_off') == 1 and view(w) < 12 and w.same_picture()); n = len(w.c.log); w.tick(14000); check('for good', len(w.c.log) == n)
    def stack():
        w = new(measure=True); page(w)
        for n in (63, 62, 61, 60): left(w); wait(w, n)
        w.tap(120, 262); w.tick(60); say(f'  stack of the MMI task: {w.low - MMI_TASK[0]} of 6140 bytes never used'); check('more than 1.5 KB of stack stay free', w.low - MMI_TASK[0] > 1500)
        for n, c in w.cost.items(): say(f'  {n}: {c[0]} calls, at most {c[1]} bytes of code run in one, {c[2]} bytes of stack')
    tests = dict(all=all_, choose=choose, in_between=in_between, no_chip=no_chip, gone=gone, missing=missing, broken_read=broken_read, damaged=damaged, ill=ill, stack=stack)
    for n, f in tests.items():
        if a.only and n not in a.only.split(','): continue
        say(n)
        try: f()
        except Exception as x: check(f'{n} came to its end', False, repr(x)[:300])
    say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__':
    sys.exit(main())
