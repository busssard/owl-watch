#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The light at night: what reaches the registers of the light while the clock is shown at night, is touched, goes dark, wakes, is covered by the original and is left.

  python3 night.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER"""
import calendar, struct, sys
from play import *

PIN = 17                                                                # its number in core/owl.c
TABLE = 0xF008D6A0                                                      # where the original keeps the address of its five levels
EMBER = 90                                                              # the lightest point of the clock at night, thousandths of white (sim/test.c)


def lightness(w):
    lin = lambda v: v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return max(int(1000 * (0.2126 * lin((c >> 11) / 31) + 0.7152 * lin((c >> 5 & 63) / 63) + 0.0722 * lin((c & 31) / 31))) for c in set(struct.unpack(f'<{240 * 284}H', w.glass)))


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True)),)); w = Watch(a.image[0].read_bytes(), a.brom.read_bytes(), names_of(a.nm)); bad = []
    log = open(a.out / 'night.log', 'w'); hist = []

    def say(*x): print(*x, flush=True); print(*x, file=log, flush=True)
    def check(t, ok, more=''): say(('  good  ' if ok else '  BAD   ') + t, more); ok or bad.append(t)
    def now():
        """thousandths of full light, both channels together, as the registers say"""
        g = lambda r: w.regs.get(r, 0); n = (g(0xA074001C) & 0x1FFF) + 1
        return sum((c >> 4 & 7) + 1 for c in (g(0xA0700C10), g(0xA0700C20)) if c & 1) * min(g(0xA0740020), n) * 1000 / n / 12
    def text(): g = lambda r: w.regs.get(r, 0); return f'{g(0xA0700C10):#x} {g(0xA0700C20):#x}, {g(0xA0740020)} of {g(0xA074001C) + 1}, {13e6 / 2 ** (g(0xA0740018) & 3) / (g(0xA074001C) + 1):.0f} times a second: {now():.2f} thousandths of full light'
    def note(r):
        old = w.writes.get(r)
        def f(n, v):
            r_ = old(n, v) if old else False
            if not r_: w.regs[r] = v
            hist.append((w.ticks, now())); return r_
        w.writes[r] = f
    def table(): p = w.r32(TABLE); return [(w.r32(p + 8 * i), w.r8(p + 8 * i + 4)) for i in range(5)]
    def most(): m = max([h[1] for h in hist] or [now()]); hist.clear(); return m
    state = lambda: w.r8(w.r32(0xF008C92C) + 3)

    w.epoch = calendar.timegm((2026, 12, 25, 19, 58, 0)); w.boot(); w.tick(200); w.button = False; w.tick(500); w.mmi(0x100893B4, 0x9639); w.tick(60)
    for r in (0xA0700C10, 0xA0700C20, 0xA074001C, 0xA0740020): note(r)
    first = table(); level = w.r8(w.r32(0xF008C92C) + 5); say('table of the original', first, 'its level', level)
    for i in range(1, 6): w.mmi(0x1008AC00, 0, i); w.tick(10); say(f'  level {i} of the original: ' + text())
    w.mmi(0x1037A548, 1); w.tick(10); before = now()
    w.stub(0x10408C6C, 0); w.mmi(0x1042E5C0); w.mmi(0x10083E48, 5, 0x6D63, 0, 0); w.mmi(0x1007B5AC, 0x6D63, 0)
    w.mmi(0x1042E540, 0); w.tick(60); check('evening: Owl Watch open, 63 percent, the rest of the table as it was', w.screen() == OWL and table()[2:] == first[2:] and 620 < now() < 640, text()); w.png(a.out / 'night_0_evening.png')
    def wait(f, n, step=20):
        for _ in range(n // step):
            if f(): return True
            w.tick(step)
        return False
    night = lambda: 9 < now() < 11 and lightness(w) <= EMBER
    w.tick(20); hist.clear()
    def awake(n):                                                       # touches from time to time, so that the light stays on
        for _ in range(n // 1000): w.menu(); w.press(5); w.tick(960)
    while w.rd(w.names['hh'], 4) != struct.pack('<i', 20): w.press(5) if w.r32(w.names['screen']) else w.menu(); w.tick(900)
    while w.r32(w.names['screen']): w.press(5)
    w.tick(1200); dim = now(); check('at eight o\'clock the clock gets black and dark', night(), text() + f', lightest point {lightness(w)} thousandths of white'); w.png(a.out / 'night_1_clock.png')
    check('table: only lines 1 and 2 are others', table()[2:] == first[2:] and table()[0] != first[0], table()[:2]); hist.clear()
    w.tap(120, 140); w.tick(20); check('a touch: two places lighter for 5 seconds', len(hist) > 0 and 21 < most() < 23, text()); w.tick(1100); check('... then as before', abs(now() - dim) < .01, text())
    w.press(); w.tick(20); w.png(a.out / 'night_2_light.png'); check('button: night light, two places lighter', 21 < now() < 23 and most() < 23, text()); w.press(); w.tick(1200)
    end = w.names['sv'] + w.mmi(w.names['os_save_size'] & ~1); slider = end - 8 + w.rd(end - 8, 8).rindex(4)      # place of the slider for the night: the last setting, 4 at the start
    for place, want in enumerate((17, 28, 42, 67, 100, 150, 220, 330, 500, 750, 990)):                # every light of the night: does the chip get what the core wants?
        w.uc.mem_write(slider, bytes([min(place, 8)])); w.tick(12)
        if place > 8: w.uc.mem_write(slider, bytes([place - 2])); w.tap(120, 140); w.tick(12)
        g = lambda r: w.regs.get(r, 0); check(f'wanted {want / 100} percent', abs(now() * 10 / want - 1) < .03, text() + f', a pulse takes {g(0xA0740020) / 1.625:.1f} millionths of a second')
    w.uc.mem_write(slider, bytes([4])); w.tick(1200); dim = now()
    check('the light goes off by itself', wait(lambda: state() == 0, 12000, 100) and now() == 0, text()); w.tick(1500); hist.clear()
    w.mmi(0x1037A548, 1); w.tick(200); check('wakes dark, without a flash', night() and most() <= dim + .01 and w.same_picture(), text())
    slowest = 0                                                         # how long after the light do we notice it? The slow timer comes only every 5 s, at any moment of it
    for k in range(6):
        w.mmi(0x103FA5E8); w.tick(1300 + 181 * k); w.mmi(0x1037A548, 1); t = w.ticks
        while w.r32(w.names['dark']) and w.ticks - t < 1500: w.tick()
        slowest = max(slowest, w.ticks - t)
    check('light on: noticed in a quarter of a second, whenever it comes', slowest < 55, f'{slowest * 4.615:.0f} ms at most in 6 tries'); w.tick(60)
    # the original covers us: its own first game stands for a call or an alarm
    w.mmi(0x1042B084); w.tick(60); check('covered by the original: all of its light is back', w.screen() != OWL and table() == first and abs(now() - before) < .01 and w.regs[0xA0700C10] & 0x70 == 0x50, text()); w.png(a.out / 'night_3_covered.png')
    w.mmi(0x100893B4, 0x8ABA); w.tick(60); check('back: dark again', w.screen() == OWL and night(), text())
    while state(): w.tick(100)
    w.mmi(0x1042B084); w.tick(60); check('covered while the glass was off: table and current are the old ones', table() == first and w.regs[0xA0700C10] & 0x70 == 0x50); w.mmi(0x1037A548, 1); w.tick(60); check('... and its light comes on fully', abs(now() - before) < .01, text())
    w.mmi(0x100893B4, 0x8ABA); w.tick(60); check('back: dark again', w.screen() == OWL and night(), text())
    w.button_down(); w.tick(500); check('held for two seconds: PIN of the parents, level 1 of the original', w.r32(w.names['screen']) != 0 and 190 < now() < 200, text() + f', lightest point {lightness(w)}'); w.png(a.out / 'night_4_pin.png')
    w.tick(41); w.button_long(); w.tick(420); w.png(a.out / 'night_5_page.png'); check('held for four seconds: our own page, level 1', w.r32(w.names['page']) == 1 and 190 < now() < 200, text() + f', lightest point {lightness(w)}'); w.button_up(); w.tick(14)
    w.tap(120, 65 + 22); w.tick(1200); check('"Weiter": the clock, dark', night(), text())
    while state(): w.tick(100)
    w.button_down(); w.tick(600); check('glass off, button held for two seconds: PIN of the parents', state() == 2 and w.r32(w.names['screen']) == PIN and 190 < now() < 200, text()); w.button_up(); w.tick(80)
    while w.r32(w.names['screen']): w.press()
    # by day: the two sliders
    w.epoch += 14 * 3600; w.tick(300)
    w.menu(); w.tap(180, 180 + 22); w.tap(200, 210 + 22); w.tap(120, 60 + 22); w.png(a.out / 'night_6_sliders.png'); seen = []
    for y, xs in ((90, range(20, 230, 6)), (190, range(20, 230, 6))):
        for i, x in enumerate(xs): w.pen(x, y + 22 + 7, 2 if i else 0); w.tick(5); seen.append(round(now(), 2))
        w.png(a.out / f'night_7_slider{y}.png'); w.pen(xs[-1], y + 22 + 7, 1); w.tick(5); say(f'  slider at row {y}, thousandths of full light:', sorted(set(seen))); check('the light follows the finger', len(set(seen)) == (11 if y == 90 else 9) and seen == sorted(seen), text() + ' after the finger is lifted'); seen = []
    w.button_down(); w.tick(541); w.button_long(); w.tick(400); w.button_up(); w.tick(14); w.tap(120, 123 + 22); w.tick(60)
    check('left for the old menus: all light is back', w.screen() != OWL and table() == first and w.r8(w.r32(0xF008C92C) + 5) == level and abs(now() - before) < .01, text())
    say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__':
    sys.exit(main())
