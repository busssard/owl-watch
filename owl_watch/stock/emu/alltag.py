#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Every day inside the original software: a short press on the clock switches the light off, a touch brings the clock back, and the sip of water at ten o'clock switches the
light on, once, moves, and goes again. Looked at is the state of the light that the original keeps, and what reaches the glass.

  python3 alltag.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER"""
import calendar, sys
from play import *

DAY, WASSER = 7, 119                                                    # numbers in core/owl.c and core/alltag.h


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True)),)); w = Watch(a.image[0].read_bytes(), a.brom.read_bytes(), names_of(a.nm)); bad = []

    def say(*x): print(*x, flush=True)
    def check(t, ok, more=''): say(('  good  ' if ok else '  BAD   ') + t, more); ok or bad.append(t)
    page = lambda: w.r32(w.names['screen']); light = lambda: w.r8(w.r32(0xF008C92C) + 3); seconds = lambda t: (w.ticks - t) * 0.004615
    def until(f, s, step=5):
        t = w.ticks
        while seconds(t) < s:
            if f(): return seconds(t)
            w.tick(step)
    w.epoch = calendar.timegm((2026, 12, 28, 9, 57, 30)); w.boot(); w.tick(200); w.button = False; w.tick(500); w.mmi(0x100893B4, 0x9639); w.tick(60)
    w.stub(0x10408C6C, 0); w.mmi(0x1042E5C0); w.mmi(0x10083E48, 5, 0x6D63, 0, 0); w.mmi(0x1007B5AC, 0x6D63, 0); w.mmi(0x1042E540, 0); w.tick(60)
    check('Owl Watch open, clock, light on', w.screen() == OWL and page() == 0 and light() != 0); face = bytes(w.glass)
    w.press(); t = until(lambda: light() == 0, 5); check('short press on the clock: the light goes off', t is not None and page() == 0, f'{t} s'); n = len(w.sent); w.tick(200); check('nothing is sent to the dark glass', len(w.sent) == n)
    w.mmi(0x1037A548, 1); w.tick(60); check('light on again: the clock', light() != 0 and page() == 0 and w.same_picture())
    w.menu(); check('a tap opens the menu', page() == 1); w.press(); check('button: back to the clock, the light stays on', page() == 0 and light() != 0)
    w.menu(); w.tap(180, 60 + 22); w.tick(20); check('Mein Tag', page() == DAY and w.same_picture()); w.png(a.out / 'alltag_tag.png'); w.press(); w.press(); w.press()
    t = until(lambda: light() == 0, 30); check('dark again', light() == 0 and page() == 0)
    t = until(lambda: page() == WASSER, 200, 50); check('ten o\'clock: the sip of water comes in the dark', t is not None, f'after {t} s, light {light()}')
    t = until(lambda: light() != 0, 3); check('and the light goes on', t is not None, f'{t} s'); w.tick(60); w.png(a.out / 'alltag_wasser1.png'); n = len(w.sent); w.tick(200); check('it moves', len(w.sent) - n > 5, len(w.sent) - n)
    w.tick(500); n = len(w.sent); w.tick(200); check('then it stands still', len(w.sent) == n and w.same_picture(), len(w.sent) - n); w.png(a.out / 'alltag_wasser2.png')
    t = until(lambda: page() == 0, 40); check('it closes by itself, there is the clock', t is not None, f'{t} s'); t = until(lambda: light() == 0, 60); check('dark again, the light was not switched on a second time', t is not None, f'{t} s'); w.tick(2000); check('and stays dark', light() == 0)
    say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__':
    sys.exit(main())
