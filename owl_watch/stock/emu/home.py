#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests what happens at the start, with the real home screen, menus and alarm window of the original, and with our program broken on purpose.

  python3 home.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER [--only NAME]

Crash means here: an endless loop, or an instruction that does not exist, in place of our code. The machine starts again after a restart by software
(owl_alive), or when nobody has answered the watchdog for 4.1 s (measured on the real watch), and then with the reason "restarted" set."""
import struct, sys, time
from play import *

OWL, HOME, MENU, ALARM, GAME1 = 0xEE01, 0x6D40, 0x6D66, 0xB9EC, 0x8AB9
NAME = {OWL: 'Owl Watch', HOME: 'original home', MENU: 'original menu', ALARM: 'alarm of the original', GAME1: 'original game'}


def total(b):
    v = 0
    for x in struct.unpack(f'<{len(b) // 4}I', b): v = ((v << 5 | v >> 27) + x) & 0xFFFFFFFF
    return v


def broken(image, at, code):
    """our program with other code at one place, and the right sums again. It lies in two rooms, see port.ld"""
    b = bytearray(image); at -= 0x10000000; b[at:at + len(code)] = code; h = 0x187000; size = struct.unpack_from('<I', b, h + 4)[0]; more = struct.unpack_from('<I', b, h + 24)[0]
    struct.pack_into('<I', b, h + 28, total(b[0xFACE0:0xFACE0 + more]))
    struct.pack_into('<I', b, h + 8, total(b[h + 12:h + size])); return bytes(b)


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True)), ('--only', dict(default='')))); image, brom, names = a.image[0].read_bytes(), a.brom.read_bytes(), names_of(a.nm)
    bad = []; log = open(a.out / 'home.log', 'a')

    def say(*x): print(*x, flush=True); print(*x, file=log, flush=True)
    def check(t, ok, more=''): say(('  good  ' if ok else '  BAD   ') + t, more); ok or bad.append(t)
    def new(img=image, hold=False, **k): w = Watch(img, brom, names, **k); w.hold = hold; w.exceptions = True; w.start(); return w
    def on(w): s = w.screen(); return NAME.get(s, hex(s))
    def wait(w, secs, screen):
        """how long until this screen is on top"""
        t = w.ticks
        while w.ticks - t < secs * 217:
            if w.screen() == screen: return round((w.ticks - t) / 216.7, 1)
            w.tick(20)
        return None
    def past_alarm(w):                                                              # the clock of this script jumps at the start, so an alarm that was set in the backup rings at once
        w.tick(200); seen = w.screen() == ALARM
        if seen: w.png(a.out / 'alarm.png'); w.tap(45, 267); w.tick(60)
        return seen
    def old_stays(w, secs): t = wait(w, secs, OWL); return t is None and w.screen() in (HOME, ALARM)

    def normal():
        w = new(); rang = past_alarm(w); check('home of the original comes first', w.screen() == HOME, 'after its alarm window was closed' if rang else ''); w.png(a.out / 'home_original.png')
        t = wait(w, 12, OWL); check('Owl Watch opens by itself', t is not None, f'{t} s later'); w.tick(20); w.png(a.out / 'home_owl.png'); check('picture', w.same_picture())
        w.menu(); w.press(); check('button works, original group 0x9639 is ' + ('still there' if w.mmi(0x100756DC, 0x9639) else 'gone'), w.screen() == OWL and w.same_picture(), on(w)); w.png(a.out / 'home_button.png')
        w.mmi(0x1042B084); w.tick(60); check('covered', w.screen() == GAME1); w.tick(1500); check('stays covered, we do not push ourselves in front', w.screen() == GAME1)
        w.mmi(0x100893B4, 0x8ABA); w.tick(40); check('back', w.screen() == OWL and w.same_picture())
        w.button_down(); w.tick(541); w.button_long(); w.tick(400); w.button_up(); w.tick(14); w.tap(120, 123 + 22); w.tick(250); w.png(a.out / 'home_menu.png'); check('"Altes Menue" opens the menu of the original', w.screen() == MENU, on(w))
        w.tick(2500); check('and we leave it alone', w.screen() == MENU, on(w))
        w.mmi(0x1037A460); w.tick(30); check('go home', w.screen() == HOME, on(w)); t = wait(w, 10, OWL); check('then Owl Watch comes back', t is not None, f'{t} s later'); w.tick(30); check('picture', w.same_picture())
        w.mmi(0x1037A460); w.tick(30); check('"go home" of the original while we are open', w.screen() == HOME, on(w)); t = wait(w, 10, OWL); check('back again', t is not None, f'{t} s later')
        light = lambda: w.r8(w.r32(0xF008C92C) + 3)
        w.tick(40); face = bytes(w.glass); w.menu(); w.tap(60, 60 + 22); w.tap(180, 60 + 22); w.png(a.out / 'home_page.png'); asked = bytes(w.glass); check('a question is open', asked != face); n = w.ticks
        for _ in range(200):
            if not light(): break
            w.tick(100)
        check('light goes off by itself', light() == 0, f'{(w.ticks - n) / 216.7:.0f} s after the last touch, on a question'); n = len(w.sent); w.tick(600); check('nothing is sent in the dark', len(w.sent) == n)
        first = []; w.on_picture = lambda: first.append(bytes(w.glass)); w.mmi(0x1037A548, 1); w.tick(100); w.on_picture = None
        old = sum(1 for p in first if p != asked); check('light on: the same question at once, from the first picture on', bool(first) and old == 0 and bytes(w.glass) == asked, f'{len(first)} pictures, {old} different'); w.png(a.out / 'home_wake.png'); check('picture', w.same_picture())
        for _ in range(200):
            if not light(): break
            w.tick(100)
        w.tick(217 * 310); first.clear(); w.on_picture = lambda: first.append(bytes(w.glass)); w.mmi(0x1037A548, 1); w.tick(100); w.on_picture = None
        old = sum(1 for p in first if p == asked); check('after more than five minutes of dark: the clock at once, never the old page', bool(first) and old == 0 and w.r32(names['screen']) == 0 and w.same_picture(), f'{len(first)} pictures, {old} with the question'); w.png(a.out / 'home_wake_late.png')
        w.menu(); w.tap(60, 60 + 22); w.tap(180, 60 + 22); w.png(a.out / 'home_page2.png')

    def held(): w = new(hold=True); past_alarm(w); check('button held at the start: the original stays', old_stays(w, 15), on(w))
    def late():
        w = new(); past_alarm(w); w.tick(200); w.button = True; w.tick(300); w.button = False; check('button pressed in the first 5 seconds of home: the original stays', old_stays(w, 15), on(w))
    def after_fault():
        w = new(restarted=True); past_alarm(w); check('restarted by the watchdog, and no storage chip to count the faults on: the original stays (with a chip: speicher.py)', old_stays(w, 20), on(w))
        w.stub(0x10408C6C, 0); w.mmi(0x1042E5C0); w.mmi(0x1042E540, 0); w.tick(40); check('the list of games opens Owl Watch all the same', w.screen() == OWL)
        w.tick(200); w.mmi(0x1037A460); t = wait(w, 12, OWL); check('opened by hand once: from now on it comes back by itself', t is not None, f'{t} s later')

    def damaged():
        """one bit is wrong, in each part of the program: the start function sees it by the sums"""
        for title, at in (('first room', 0x188000), ('second room', 0xFACE1), ('fonts', 0x3CD100)):
            b = bytearray(image); b[at] ^= 4; w = new(bytes(b)); past_alarm(w); stays = old_stays(w, 12); w.stub(0x10408C6C, 0); w.mmi(0x1042E5C0); w.mmi(0x1042E540, 0); w.tick(60)
            check(f'one wrong bit in the {title}: the original stays, the list of games opens nothing either', stays and w.screen() != OWL, on(w))

    def crash(title, at, code, secs):
        img = broken(image, at, code); w, ram, turns = None, None, []
        for n in range(5):
            try:
                w = Watch(img, brom, names, restarted=n > 0, ram=ram); w.exceptions = True; w.start()
                if n: past_alarm(w); turns.append('original stays' if old_stays(w, 20) else 'OPENED AGAIN: ' + on(w))
                else: past_alarm(w); w.tick(3000); w.tick(int(secs * 217)); turns.append('no crash seen')
            except (Restart, Stuck, AssertionError) as x: turns.append(f'crash, {str(x)[:150]}, {(w.ticks - 700) / 216.7:.0f} s after switching on'); ram = w.ram.raw
        say('  ', title, turns); check(f'{title}: one crash, then the original stays, four more restarts', turns[0].startswith('crash') and turns[1:] == ['original stays'] * 4)

    def always(title, at, code):
        """a fault in front of the counter (speicher.h) cannot be counted, so it comes again at each start. The way out is the button"""
        img = broken(image, at, code); ends = []
        for n in range(3):
            try: w = new(img, restarted=n > 0); past_alarm(w); seen = w.screen() in (HOME, ALARM); w.tick(3000); ends.append('no crash seen')
            except (Restart, Stuck, AssertionError) as x: ends.append('crash' if seen else 'crash before the home of the original'); say('  ', str(x)[:150])
        check(f'{title}: it comes again at each start, but always after the home screen of the original', ends == ['crash'] * 3, ends)
        w = new(img, hold=True, restarted=True); past_alarm(w); check(f'{title}: the button held at the start keeps the original', old_stays(w, 20), on(w))
    def first_line(): always('endless loop in our first line', names['owl_start'], bytes.fromhex('fee7'))
    def wrong_code(): always('instruction that does not exist in our first line', names['owl_start'], bytes.fromhex('00de'))
    def in_tick(): crash('endless loop in the core, no storage chip', names['core_tick'], bytes.fromhex('fee7'), 8)
    tests = dict(normal=normal, held=held, late=late, after_fault=after_fault, damaged=damaged, first_line=first_line, in_tick=in_tick, wrong_code=wrong_code)
    for n, f in tests.items():
        if a.only and n not in a.only.split(','): continue
        say(n)
        try: f()
        except Exception as x: check(f'{n} came to its end', False, repr(x)[:300])
    say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__':
    sys.exit(main())
