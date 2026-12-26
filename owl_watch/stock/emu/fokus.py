#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The focus inside the original software: starting it with a held finger, every way out that the button and the glass give, the light by day, the bell at its end.

  python3 fokus.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER [--only start,rest,end]"""
import calendar, sys, time
from home import *
try: from speaker import Speaker                                                    # the way out of the sound. Without it the original waits for ever when a bell is stopped, also the one of the timer: then its functions are only noted
except ImportError: Speaker = None

CLOCK, PIN, TOOLS, NLIGHT, ELTERN, FOKUS, FOKUS_JA = 0, 17, 3, 27, 80, 40, 41        # numbers of the pages in the core


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True)), ('--only', dict(default='')))); image, brom, names = a.image[0].read_bytes(), a.brom.read_bytes(), names_of(a.nm); bad = []

    def say(*x): print(*x, flush=True)
    def check(t, ok, more=''): say(('  good  ' if ok else '  BAD   ') + t, more); ok or bad.append(t)
    var = lambda w, n: w.r32(names[n]); page = lambda w: var(w, 'screen'); runs = lambda w: w.mmi(names['os_fokus'] & ~1) == 1
    light = lambda w: w.r8(w.r32(0xF008C92C) + 3)

    def ready():
        w = Watch(image, brom, names); w.exceptions = True; w.spk = Speaker(w) if Speaker else None; w.epoch = calendar.timegm((2027, 1, 13, 16, 10, 0)); w.start(); w.tick(150); w.off, w.bells = [], []
        w.stub(0x1036C508, lambda m: w.off.append(m.ticks) or 0)                     # switching off is only noted
        play = lambda *x: w.bells.append((w.ticks, w.arg(6) & 15)) or 0              # a WAV in memory is played
        if Speaker: w.at(0x103A9ABC, play)
        else: w.stub(0x103A9ABC, play); w.stub(0x10378708, 0); w.stub(0x1037593C, 0)
        if w.screen() == ALARM: w.tap(45, 267); w.tick(60)
        w.stub(0x10408C6C, 0); w.mmi(0x1042E5C0); w.mmi(0x1042E540, 0); w.tick(60); return w
    def to_page(w):                                                                  # menu, tools, push up, first tile
        while page(w): w.press()
        w.menu(); w.tap(180, 202); check('tools', page(w) == TOOLS); w.pen(120, 220, 0)
        for y in range(200, 90, -20): w.pen(120, y, 2); w.tick(3)
        w.pen(120, 95, 1); w.tick(80); w.png(a.out / 'fokus_0_werkzeug.png'); w.tap(40, 42); w.tick(10); check('second page, first tile: "Fokus"', page(w) == FOKUS and w.same_picture(), page(w)); w.png(a.out / 'fokus_1_wahl.png')
    def begin(w, tile):
        to_page(w); w.tap(tile % 2 * 120 + 60, 36 + tile // 2 * 56 + 28 + 22); check('a length: the page with the end', page(w) == FOKUS_JA and w.same_picture(), page(w)); w.png(a.out / 'fokus_2_start.png')
        w.pen(120, 234, 0); w.tick(420); w.pen(120, 234, 1); w.tick(20); check('held for two seconds: the clock of the night, by day', runs(w) and page(w) == CLOCK and w.same_picture(), page(w))

    def start():
        w = ready(); to_page(w); w.tap(60, 200); check('one tap on "Start" does nothing', w.tap(120, 227) is None and page(w) == FOKUS_JA and not runs(w))
        w.pen(120, 234, 0); w.tick(180); w.png(a.out / 'fokus_3_halten.png'); check('0.8 seconds: the button fills, picture', w.same_picture()); w.pen(120, 234, 1); w.tick(20); check('... and let go: nothing', page(w) == FOKUS_JA and not runs(w))
        while page(w): w.press()
        begin(w, 2); w.png(a.out / 'fokus_4_uhr.png'); w.tick(1200); check('5 seconds later: the dim light of the night', var(w, 'shown') == 100, var(w, 'shown')); w.tap(120, 140); w.tick(12); check('a touch: 20 percent for a moment', var(w, 'shown') == 2000 and page(w) == CLOCK, var(w, 'shown')); w.tick(1200); check('... then dim again', var(w, 'shown') == 100)
        for x in range(20, 240, 50):
            for y in range(12, 284, 60): w.tap(x, y, 3)
        check('taps everywhere open nothing', page(w) == CLOCK and runs(w), page(w)); w.press(); check('button: the clock with the date', page(w) == NLIGHT); w.png(a.out / 'fokus_5_knopf.png'); w.press()

    def rest():
        w = ready(); begin(w, 7); w.button_down(); w.tick(541); check('button held for 2 seconds: the page for the PIN', page(w) == PIN); w.button_long(); w.tick(420); w.png(a.out / 'fokus_6_pin.png')
        check('held for 4 seconds: still that page, no way to the old menus', page(w) == PIN and var(w, 'page') == 0 and w.screen() == OWL and w.same_picture()); w.tick(400); check('no switching off before 8 seconds', not w.off)
        w.tick(500); check('held for 8 seconds: the original is asked once to switch off', len(w.off) == 1, w.off); w.button_up(); w.tick(14); w.names['asked_off'] and w.w32(w.names['asked_off'], 0)
        while page(w): w.press()
        w.mmi(0x1042B084); w.tick(60); check('covered by the original', w.screen() == GAME1); w.mmi(0x100893B4, 0x8ABA); w.tick(40); check('back: it goes on', w.screen() == OWL and runs(w) and page(w) == CLOCK and w.same_picture())
        for _ in range(120):
            if not light(w): break
            w.tick(100)
        w.tick(1300); check('the glass goes dark by itself', light(w) == 0 and runs(w)); w.mmi(0x1037A548, 1); w.tick(60); check('woken: the clock, 20 percent, so that it can be read by day', page(w) == CLOCK and var(w, 'shown') == 2000 and w.same_picture(), var(w, 'shown'))
        w.mmi(0x103FA5E8); w.tick(1300); w.button_down(); w.tick(541); check('held in the dark: the page for the PIN', page(w) == PIN, page(w)); w.button_long(); w.tick(500); check('... and no old menus either', page(w) == PIN and var(w, 'page') == 0); w.button_up(); w.tick(20)
        while page(w): w.press()
        w.mmi(0x1037A460); w.tick(60); w.mmi(0x1042E540, 0); w.tick(60); check('our program closed and opened again: it goes on', w.screen() == OWL and runs(w) and page(w) == CLOCK, page(w))
        # the parents: PIN 1 2 3 4, then the upper right field
        w.button_down(); w.tick(541); w.button_up(); w.tick(14)
        for x, y in ((40, 68), (120, 68), (200, 68), (40, 115)): w.tap(x, y + 22)
        check('PIN: the menu of the parents', page(w) == ELTERN and runs(w), page(w)); w.tick(120); w.png(a.out / 'fokus_7_eltern.png'); w.tap(180, 25 + 22); w.tick(20); check('"Fokus beenden": the clock of the day', not runs(w) and page(w) == CLOCK and w.same_picture() and var(w, 'shown') == 6300, var(w, 'shown')); w.png(a.out / 'fokus_8_tag.png')
        w.button_down(); w.tick(541); w.button_long(); w.tick(420); check('now four seconds lead to the page with the old menus again', var(w, 'page') == 1); w.button_up(); w.tick(14); check('no bell in all this time', not w.bells, w.bells)

    def end():
        w = ready(); begin(w, 0); t = w.ticks; n = var(w, 'fo_end') - var(w, 'now'); say(f'   {n} seconds are left'); check('10 minutes at most, to the full minute', 530 < n <= 600 and var(w, 'fo_end') % 60 == 0)
        while w.ticks - t < 700 * 217 and var(w, 'fo_known'): w.tick(100)
        s = (w.ticks - t) / 216.7; w.tick(700); check('it ends by itself in time', not runs(w) and n - 3 < s < n + 8, f'{s:.0f} s'); check('one soft bell', len(w.bells) == 1 and w.bells[0][1] in (8, 13), w.bells)      # 13: the core makes the sound and its loudness (sound.h)
        check('the light is on, the clock of the day', page(w) == CLOCK and light(w) > 0 and w.same_picture()); w.png(a.out / 'fokus_9_ende.png')
        w.tick(1500); check('and no second one', len(w.bells) == 1, w.bells); w.menu(); check('the menu opens again', page(w) == 1, page(w))

    for n, f in dict(start=start, rest=rest, end=end).items():
        if a.only and n not in a.only.split(','): continue
        say(n); t = time.time()
        try: f()
        except Exception as x: check(f'{n} came to its end', False, repr(x)[:300])
        say(f'   {time.time() - t:.0f} s')
    say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__':
    sys.exit(main())
