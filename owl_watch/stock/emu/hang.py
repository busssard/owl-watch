#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests owl_alive(): our program is broken on purpose at one place after the other, then somebody opens it from the list of games and uses it.
Expected: the chip restarts and the original starts. Whether Owl Watch comes back by itself then is tested in speicher.py: it needs the storage chip to count the faults. Then the whole program: normal use, and everything that must NOT restart the watch.

  python3 hang.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER [--only NAME]"""
import struct, sys
from home import *

LOOP, NONE, LOCKED = bytes.fromhex('fee7'), bytes.fromhex('00de'), None
# a wrong pointer: ldr r0, [pc, 4]; ldr r0, [r0]; bx lr; nop; address where nothing lies
WRONG = bytes.fromhex('0148 0068 7047 c046'.replace(' ', '')) + struct.pack('<I', 0x5A5A5A58)
# interrupts off, then an endless loop: bx pc; nop; (ARM) mrs r0, cpsr; orr r0, r0, #0xC0; msr cpsr_c, r0; b itself
LOCKED = bytes.fromhex('7847 c046'.replace(' ', '')) + struct.pack('<4I', 0xE10F0000, 0xE38000C0, 0xE121F000, 0xEAFFFFFE)


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True)), ('--only', dict(default='')))); image, brom, names = a.image[0].read_bytes(), a.brom.read_bytes(), names_of(a.nm)
    bad = []

    def say(*x): print(*x, flush=True)
    def check(t, ok, more=''): say(('  good  ' if ok else '  BAD   ') + t, more); ok or bad.append(t)
    def boot(img, **k):
        w = Watch(img, brom, names, **k); w.exceptions = True; w.start(); w.tick(150)
        if w.screen() == ALARM: w.tap(45, 267); w.tick(60)
        w.stub(0x10408C6C, 0); w.mmi(0x1042E5C0); return w

    def broken_at(title, name, code, touch=False):
        """touch: this function is reached only by a finger. "quiet" does the same with the good program, there nothing restarts"""
        at = names[name]; code = (b'\xC0\x46' + code) if at & 3 and code not in (LOOP, NONE) else code
        w = boot(broken(image, at, code)); t = w.ticks; ended = None
        try:
            for do in (lambda: w.mmi(0x1042E540, 0, wait=300),) + ((lambda: w.pen(100, 100, 0),) if touch else ()):
                t = w.ticks
                try: do()
                except Stuck: pass
            w.tick(2600)
        except (Restart, Stuck) as x: ended = str(x)[:230]
        took = round((w.ticks - t) * 0.004615, 1)
        check(f'{title} in {name}()', bool(ended) and took < 7, f'restart {took} s after {"the touch" if touch else "opening"}: {ended}' if ended else 'NO RESTART')

    def after():
        w = boot(image, restarted=True); w.tick(2000); check('start after such a restart, without a storage chip: the original, Owl Watch stays closed', w.screen() == HOME, hex(w.screen())); w.mmi(0x1042E540, 0); w.tick(40); check('and opens from the list', w.screen() == OWL)

    def quiet():
        w = boot(image); longest = [0, None]; t0 = [None]
        w.mmi(0x1042E540, 0); w.tick(1500); check('open for 7 s', w.screen() == OWL and w.same_picture()); check('timer of the kernel is there', w.r32(0x1A2B40 + 0x54) != 0)
        w.menu(); w.tap(60, 82); w.tick(300); w.mmi(0x1042B084); w.tick(2600); check('covered for 12 s', w.screen() == GAME1); w.mmi(0x100893B4, 0x8ABA); w.tick(40); check('back', w.screen() == OWL and w.same_picture())
        w.uc.mem_write(ROOM + 0x200, bytes.fromhex('014b 1868 0028 fcd1 7047 c046'.replace(' ', '')) + struct.pack('<I', ROOM + 0x240)); w.uc.mem_write(ROOM + 0x200, struct.pack('<6HI', 0x4B02, 0x6818, 0x2800, 0xD1FC, 0x4770, 0x46C0, ROOM + 0x240)); w.w32(ROOM + 0x240, 1)
        t = w.ticks
        try: w.mmi(ROOM + 0x200, wait=2200)                                          # the original is busy for 10 s in the MMI task, for example with a big file
        except Stuck: pass
        w.w32(ROOM + 0x240, 0); w.tick(100); check(f'the original itself works for {(w.ticks - t) * 0.004615:.0f} s in the same task: no restart', w.screen() == OWL)
        light = lambda: w.r8(w.r32(0xF008C92C) + 3); page = lambda: w.r32(names['screen'])
        while page(): w.press()
        w.menu(); w.tap(60, 82); w.tap(180, 82); old = page(); t = w.ticks; w.png(a.out / 'question.png')
        for _ in range(300):
            if not light(): break
            w.tick(100)
        check('a question was open, light off', old != 0 and light() == 0, f'{(w.ticks - t) * 0.004615:.0f} s after the last touch'); n = len(w.sent)
        w.tick(4000); check('dark for 18 s, nothing sent, the question is still open', light() == 0 and len(w.sent) == n and page() == old)
        seen = []; w.on_picture = lambda: seen.append(bytes(w.glass)); w.mmi(0x1037A548, 1); w.tick(200); w.on_picture = None
        check('light again: the same question from the first picture on', page() == old and w.same_picture() and bool(seen) and all(x == bytes(w.glass) for x in seen), f'{len(seen)} pictures'); w.png(a.out / 'wake.png')
        for _ in range(300):
            if not light(): break
            w.tick(100)
        w.tick(217 * 310); check('dark for more than five minutes: the core shows its clock', light() == 0 and page() == 0, page()); seen.clear(); w.on_picture = lambda: seen.append(bytes(w.glass)); w.mmi(0x1037A548, 1); w.tick(200); w.on_picture = None
        check('light: the clock from the first picture on, never the old page', page() == 0 and w.same_picture() and bool(seen) and all(x == bytes(w.glass) for x in seen), f'{len(seen)} pictures'); w.png(a.out / 'wake_late.png')
        w.menu(); w.tap(60, 82); w.tap(180, 82); check('the same question is there again', page() == old); w.png(a.out / 'question2.png')
        w.button_down(); w.tick(541); w.button_long(); w.tick(400); w.button_up(); w.tick(14); w.tap(120, 145); w.tick(1500); check('left for 7 s', w.screen() != OWL and w.mmi(0x100756DC, 0xEE00) == 0, NAME.get(w.screen(), hex(w.screen())))
        w.mmi(0x1042E540, 0); w.tick(1500); check('open again', w.screen() == OWL)

    tests = {'loop_start': lambda: broken_at('endless loop', 'owl_start', LOOP), 'loop_tick': lambda: broken_at('endless loop', 'core_tick', LOOP), 'loop_pen': lambda: broken_at('endless loop', 'os_touch', LOOP, touch=True),
             'loop_entry': lambda: broken_at('endless loop', 'send', LOOP), 'loop_core': lambda: broken_at('endless loop', 'os_tick', LOOP), 'wrong_pointer': lambda: broken_at('wrong pointer', 'os_tick', WRONG),
             'no_code': lambda: broken_at('instruction that does not exist', 'os_tick', NONE), 'locked': lambda: broken_at('interrupts locked, endless loop', 'os_tick', LOCKED), 'after': after, 'quiet': quiet}
    for n, f in tests.items():
        if a.only and n not in a.only.split(','): continue
        say(n)
        try: f()
        except Exception as x: check(f'{n} came to its end', False, repr(x)[:300])
    say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__':
    sys.exit(main())
