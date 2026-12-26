#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The lamp and the glass as a lamp: on only while the page Licht is open, lit and its switch is on, for 5 minutes at most, off in every other case, also after a hang and at every start of the original.
Looked at are the registers: pin 8 and the light part 5. That the LED shines cannot be seen here.

  python3 lamp.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER"""
import sys
from home import *


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True)),)); image, brom, names = a.image[0].read_bytes(), a.brom.read_bytes(), names_of(a.nm); bad = []

    def say(*x): print(*x, flush=True)
    def check(t, ok, more=''): say(('  good  ' if ok else '  BAD   ') + t, more); ok or bad.append(t)
    def machine(**k):
        w = Watch(image, brom, names, **k); w.exceptions = True; w.pin = w.log = None; w.times = []
        def pin(level): return lambda n, v: (setattr(w, 'pin', level), w.times.append((w.ticks, level)), False)[2] if v & 0x100 else False
        w.writes[0xA0020304], w.writes[0xA0020308] = pin(1), pin(0); return w
    def state(w): return w.pin, w.regs.get(0xA0700C80, 0) & 1
    def lit(w): return state(w) == (1, 1)
    def off(w): return w.pin in (0, None) and not state(w)[1]
    def ready(w):
        w.start(); w.tick(150)
        if w.screen() == ALARM: w.tap(45, 267); w.tick(60)
        w.stub(0x10408C6C, 0); w.mmi(0x1042E5C0); w.mmi(0x1042E540, 0); w.tick(60); return w
    def licht(w):
        while w.r32(names['screen']): w.press()
        w.menu(); w.tap(180, 202); w.tap(40, 142); w.tick(30)          # Werkzeug, Licht

    w = ready(machine()); check('off after the start and on the clock', off(w), state(w)); n = len(w.times)
    licht(w); w.png(a.out / 'licht.png'); check('page Licht: on', lit(w), state(w)); w.tick(400); check('stays on, and is not switched again and again', lit(w) and len(w.times) - n == 1, len(w.times) - n)
    level = lambda: w.r32(names['shown']); glow = lambda: bytes(w.glass[:2]) == b'\xff\xff'; normal = level(); check('dark page, normal light', not glow() and normal == 6300, normal)
    w.tap(180, 232); w.tick(20); w.png(a.out / 'licht_beide.png'); check('screen on too: white, full light', lit(w) and glow() and level() == 10000, level())
    w.tap(60, 232); w.tick(20); check('lamp off, screen stays', off(w) and glow() and level() == 10000); w.tap(180, 232); w.tick(20); w.png(a.out / 'licht_aus.png'); check('both off: the page stays, dark', off(w) and not glow() and level() == normal and w.r32(names['screen']) != 0)
    w.tap(60, 232); w.tick(20); check('lamp on again', lit(w))
    w.press(); check('button: off', off(w), state(w))
    licht(w); w.tap(180, 232); w.tick(20); w.mmi(0x1042B084); w.tick(60); check('covered with both on: the light of the original is back', off(w) and w.r32(names['level']) == 0 and level() == 0xFFFFFFFF, w.r32(names['level'])); w.mmi(0x100893B4, 0x8ABA); w.tick(60); check('back: both on', lit(w) and glow() and level() == 10000); w.press(); w.tick(20); check('button: both off', off(w) and level() == normal)
    licht(w); w.mmi(0x1042B084); w.tick(60); check('covered by the original: off', off(w) and w.screen() == GAME1, state(w)); w.mmi(0x100893B4, 0x8ABA); w.tick(60); check('back on the page: on', lit(w) and w.r32(names['screen']) != 0, state(w))
    w.button_down(); w.tick(541); w.button_long(); w.tick(400); w.button_up(); w.tick(30); check('our own page: off', off(w), state(w)); w.tap(120, 145); w.tick(60); check('left: off', off(w) and w.screen() != OWL, state(w))
    w.mmi(0x1042E540, 0); w.tick(60); licht(w); check('opened again: on', lit(w)); w.mmi(0x1037A460); w.tick(60); check('"go home" of the original: off', off(w) and w.screen() != OWL, state(w))
    w.mmi(0x1042E540, 0); w.tick(60); licht(w); light = lambda: w.r8(w.r32(0xF008C92C) + 3); t = w.ticks
    for _ in range(900):
        if not light(): break
        if not lit(w) and w.ticks - t < 290 / 0.004615: check('lamp stays on for 5 minutes', False, (w.ticks - t) * 0.004615); break
        w.tick(100)
    dark = (w.ticks - t) * 0.004615; w.tick(300); check('lamp and glass stay on for 5 minutes, then both are off', off(w) and light() == 0 and 285 < dark < 335, f'{state(w)}, dark {dark:.0f} s after the last touch'); w.mmi(0x1037A548, 1); w.tick(100); check('light again: the clock, lamp off', off(w) and w.r32(names['screen']) == 0, state(w))
    licht(w); offs = []; w.stub(0x1036C508, lambda m: offs.append(state(m)) or 0); w.button_down(); w.tick(541); w.button_long(); w.tick(1250); w.button_up(); check('switching off with the button: off before', offs == [(0, offs[0][1])] and off(w), offs)
    # a hang while the lamp is on
    w = ready(machine()); licht(w); check('on again', lit(w)); w._store((names['core_tick'] & ~1) - 0x10000000, bytes.fromhex('fee7')); w.uc.ctl_flush_tb(); end = None; t = w.ticks
    try: w.tick(2000)
    except Restart as x: end = str(x)
    check('endless loop with the lamp on: the guard switches it off and restarts', bool(end) and off(w), f'{state(w)} {(w.ticks - t) * 0.004615:.1f} s, {end}')
    # and if nobody switched it off: what does the original do at its start?
    w = machine(restarted=True); w.pin = 1; w.regs[0xA0700C80] = 1; w.start(); w.tick(150); check('lamp still on when the original starts: its own start switches it off', off(w), f'{state(w)}, pin low {(w.times[-1][0] if w.times else 0) * 0.004615:.1f} s after the kernel has started')
    say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__':
    sys.exit(main())
