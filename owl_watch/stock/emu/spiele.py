#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The games and the hidden tools inside the original software: the parents switch them on, then each one is played at random, also in the dark, covered by the original
and closed in the middle of a move. After every few touches: are we still on top, does tick() still run, is the glass our picture?

  python3 spiele.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER [--only unlock,muehle,vier,...] [--secs 60] [--seed 1] [--measure 1]

--secs: real seconds for each page. --measure 1: also the longest piece of work of our program and its deepest stack (slower)"""
import calendar, random, sys, time
from home import *
from speaker import Speaker

HOME_, TOOLS, WERK, ELTERN, PIN, LEARN = 0, 3, 50, 80, 17, 2
PAGES = dict(muehle=55, vier=56, codewort=57, klavier=None, metronom=None, atmen=None, waage=None, wuerfel=33, licht=None, mastermind=34)
BUSY = 0xF01A2B40 + 0x40 + 16


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True)), ('--only', dict(default='')), ('--secs', dict(type=float, default=60)), ('--seed', dict(type=int, default=1)), ('--measure', dict(type=int, default=0)))); image, brom, names = a.image[0].read_bytes(), a.brom.read_bytes(), names_of(a.nm); bad = []
    def say(*x): print(*x, flush=True)
    def check(t, ok, more=''): say(('  good  ' if ok else '  BAD   ') + t, more); ok or bad.append(t)
    var = lambda w, n: w.r32(names[n]); page = lambda w: var(w, 'screen')

    def ready():
        w = Watch(image, brom, names); w.exceptions = True; w.spk = Speaker(w); w.epoch = calendar.timegm((2027, 1, 13, 15, 10, 0)); w.start(); w.tick(150)
        w.stub(0x1036C508, lambda m: 0)                                              # switching off is not done
        if w.screen() == ALARM: w.tap(45, 267); w.tick(60)
        w.stub(0x10408C6C, 0); w.mmi(0x1042E5C0); w.mmi(0x1042E540, 0); w.tick(60); assert w.screen() == OWL
        for p in (1, 2):                                                             # the parents' page with the switches, by its own touches
            w.w32(names['screen'], WERK); w.w32(names['wpage'], p); w.w32(names['dirty'], 1); w.tick(20)
            for i in range(8):
                on = lambda: w.rd(names['sheets'] + 2 * (240 * (44 + i // 2 * 49 + 22 + 8) + i % 2 * 116 + 60), 2)
                before = on(); w.tap(i % 2 * 116 + 30, 44 + i // 2 * 49 + 24 + 22); w.tick(10)
                if p == 1 and i < 6 and on() != before: w.tap(i % 2 * 116 + 30, 44 + i // 2 * 49 + 24 + 22); w.tick(10)      # these were on already
            w.png(a.out / f'werk{p}.png')
        home(w); w.where = {}
        for p in range(3):
            for c in range(9):
                w.menu(); w.tap(180, 202); w.w32(names['tpage'], p); w.w32(names['dirty'], 1); w.tick(6)
                if c == 0: w.png(a.out / f'tools{p}.png')
                w.tap(c % 3 * 80 + 40, (30, 120, 210)[c // 3] + 22 - 8); w.tick(4); s = page(w)
                if s not in (TOOLS, HOME_): w.where.setdefault(s, (p, c))
                home(w)
        return w
    def home(w):
        for _ in range(8):
            if w.screen() != OWL or not page(w): return
            w.press()
        w.w32(names['screen'], 0); w.w32(names['dirty'], 1); w.tick(10)
    def go(w, s):
        home(w)
        if s == 34: w.menu(); w.tap(60, 60 + 22); w.tap(180, 212 + 22); w.tick(5)
        else: p, c = w.where[s]; w.menu(); w.tap(180, 202); w.w32(names['tpage'], p); w.w32(names['dirty'], 1); w.tick(6); w.tap(c % 3 * 80 + 40, (30, 120, 210)[c // 3] + 14); w.tick(4)
        return page(w) == s

    def watch_cost(w):
        """from AUTO->busy set to cleared: bytes of our code that ran, and the deepest stack"""
        lo, hi, lo2, hi2 = (names[n] for n in ('owl_head', '__code_end', '__more', '__more_end')); w.sum, w.top, w.low = 0, {}, MMI_TASK[1]
        def block(uc, ad, size, _):
            w.sum += size; sp = uc.reg_read(SP)
            if MMI_TASK[0] <= sp < w.low: w.low = sp
        def busy(uc, kind, ad, n, v, _):
            if v: w.sum = 0
            else: k = page(w); w.top[k] = max(w.top.get(k, 0), w.sum)
        w.uc.hook_add(unicorn.UC_HOOK_BLOCK, block, begin=lo, end=hi); w.uc.hook_add(unicorn.UC_HOOK_BLOCK, block, begin=lo2, end=hi2)
        for b in (BUSY, BUSY & 0x0FFFFFFF): w.uc.hook_add(unicorn.UC_HOOK_MEM_WRITE, busy, begin=b, end=b + 3)
        w.uc.ctl_flush_tb(); w.slice = max(30, w.slice * 5)

    def play(w, s, name, secs, rnd):
        end, n, away, games = time.time() + secs, 0, 0, 0; t0 = w.ticks
        if not go(w, s): check(f'{name}: opens', False, page(w)); w.png(a.out / f'{name}_nicht.png'); return
        w.png(a.out / f'{name}_0.png')
        while time.time() < end:
            c = rnd.random(); n += 1
            if c < .80: w.tap(rnd.randrange(240), rnd.choice((rnd.randrange(284), 222 + rnd.randrange(50))), rnd.randrange(1, 25)); rnd.random() < .5 and w.tick(rnd.randrange(400))
            elif c < .86:
                x, y = rnd.randrange(240), rnd.randrange(284); w.pen(x, y, 0)
                for _ in range(rnd.randrange(1, 10)): x = min(239, max(0, x + rnd.randrange(-40, 41))); y = min(283, max(0, y + rnd.randrange(-40, 41))); w.pen(x, y, 2)
                w.pen(x, y, 1)
            elif c < .90: w.mmi(0x103FA5E8); w.tick(rnd.randrange(2600)); w.mmi(0x1037A548, 1); w.tick(60); away += 1      # dark and light again
            elif c < .93: w.mmi(0x1042B084); w.tick(rnd.randrange(60)); w.mmi(0x100893B4, 0x8ABA); w.tick(40); away += 1       # covered by the original
            elif c < .95: w.mmi(0x1037A460); w.tick(rnd.randrange(100)); w.mmi(0x1042E540, 0); w.tick(40); away += 1           # closed and opened again
            elif c < .97: w.press()
            else: w.tick(rnd.randrange(1500))
            if w.screen() != OWL: w.mmi(0x1042E540, 0); w.tick(40)
            if n % 6 == 0:
                t = var(w, 'last_tick'); light = w.r8(w.r32(0xF008C92C) + 3); w.tick(60 if light else 1500)
                if var(w, 'last_tick') == t: check(f'{name}: tick() still runs', False, f'after {n} actions, open {var(w, "open")}, light {light}'); return
                if light and w.screen() == OWL and not var(w, 'page'):
                    ok = False
                    for _ in range(12):
                        ok = w.same_picture()
                        if ok: break
                        w.tick(1)
                    if not ok: w.png(a.out / f'{name}_ungleich.png'); check(f'{name}: glass and picture are the same', False, n); return
                if page(w) != s and not (light and page(w) and rnd.random() < .5): go(w, s)
            if n in (20, 60, 150): w.png(a.out / f'{name}_{n}.png')
        check(f'{name}: played, no fault', w.screen() == OWL and not w.faults, f'{n} actions, {away} times away, {(w.ticks - t0) * 0.004615 / 60:.1f} minutes on the watch')

    w = ready(); say('tools:', w.where); ids = {n: s for n, s in PAGES.items() if s}; rest = [s for s in w.where if s >= 100 or s in (31, 32)]
    if a.measure: watch_cost(w)
    todo = list(ids.items()) + [(f'page{s}', s) for s in w.where if s not in ids.values()]; rnd = random.Random(a.seed)
    for n, s in todo:
        if a.only and n not in a.only.split(','): continue
        t = time.time()
        try: play(w, s, n, a.secs, rnd)
        except (Restart, Stuck, AssertionError) as x: check(f'{n}: no fault', False, f'{x!r}'[:400] + f' page {page(w)}, faults {w.faults[:2]}, exception {w.exception}'); w = ready(); a.measure and watch_cost(w)
        if a.measure and w.top: say('     most code in one piece of work, by page:', {k: v for k, v in sorted(w.top.items(), key=lambda x: -x[1])[:4]}, f'deepest stack {MMI_TASK[1] - w.low} of 6140')
    say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__': sys.exit(main())
