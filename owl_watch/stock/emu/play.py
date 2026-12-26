#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Runs a changed image on the PC (machine.py) and uses it like a person: opens Owl Watch from the list of games, taps, presses the button,
lets the original cover it, leaves and comes back, then touches it at random for a while. Every call runs in the real MMI task of the
original with its real scheduler, screens, timers and stack. Pictures of the glass go to the folder --out.

  python3 play.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER [--minutes 10]"""
import random, struct, sys, time
from pathlib import Path
from machine import *

ROOM = 0xF01A1C00                       # 4 KB that nobody uses, in front of our memory. A small piece of code and its numbers go there
NUMBERS = ROOM + 0x80                   # four arguments, function, request, answer, done
# push {r4, lr}; a request? then take the arguments, call, keep the answer; in any case start the same timer again (5 ms); pop {r4, pc}
CALLER = bytes.fromhex('10b50b4c606900280bd00020606120686168a268e3682469a047054ca0610120e06104480521044a'
                       '044b984710bdc046801c1af07fee0000011c1af0d98a3710')      # the kind of timer that also runs while the glass is off
MMI_TASK = (0xF00B5270, 0xF00B6A6C)     # its stack, 6 KB


class Watch(Machine):
    def __init__(s, image, brom, names, say=lambda *a: None, **k):
        super().__init__(image, brom, say, **k); s.names, s.ready = names, False
        s.keys, s.low, s.ran, s.cost = [], MMI_TASK[1], set(), {}
        s.stub(0x10372528, 0)           # the tune at power on: "cannot be played", there is no sound here
        s.stub(0x700086D8, 0)           # "may the chip sleep deeply now?" no: the slow clock of this sleep is not simulated
        s.stub(0x1035D354, 0)           # waiting for the answer of the sound task
        for a in (0x1008B7AA, 0x1008B7C2, 0x1008B7E2): s.stub(a, 0)                # "part x of the chip is in use, do not sleep"
        s.stub(0x102F9D18, Watch._key)  # where the software asks for the next event of the keyboard

    def _key(s):
        if not s.keys: return 0
        s.uc.mem_write(s.arg(0), bytes(s.keys.pop(0))); return 1

    def guest(s, f, *a):
        """a short call inside the idle task"""
        while not s.idle: s.tick()
        regs = R + [SP, LR, PC, CPSR]; old = [s.uc.reg_read(r) for r in regs]
        for r, v in zip(R, a): s.uc.reg_write(r, v & 0xFFFFFFFF)
        s.uc.reg_write(LR, ROOM + 0x101); s.uc.reg_write(PC, f & ~1); s.uc.reg_write(CPSR, old[-1] | 0x20)
        s.uc.emu_start(f | 1, ROOM + 0x100, timeout=2000000)
        assert s.pc & ~1 == ROOM + 0x100, f'call of {f:#x} did not come back, {s.pc:#x}'
        for r, v in zip(regs, old): s.uc.reg_write(r, v)

    def mmi(s, f, *a, wait=400):
        """calls a function inside the MMI task, from a timer of the original that runs all the time. Returns r0"""
        if not s.ready: s.uc.mem_write(ROOM, CALLER); s.guest(0x10378AD9, 0xEE7F, 5, ROOM | 1); s.ready = True
        s.uc.mem_write(NUMBERS, struct.pack('<8I', *([x & 0xFFFFFFFF for x in a] + [0] * (4 - len(a))), f | 1, 1, 0, 0))
        for _ in range(wait):
            s.tick()
            if s.r32(NUMBERS + 28): return s.r32(NUMBERS + 24)
        raise Stuck(f'the MMI task did not finish {f:#x} in {wait} ticks')

    # ---------- finger and button, from the queues of the original on ----------
    def pen(s, x, y, how):
        """how: 0 down, 1 up, 2 moved. x, y as the touch chip gives them"""
        q, b = 0xF011E284, 0xF011DB54; s.w32(q + 8, b); s.w32(q + 4, 1)
        s.uc.mem_write(b, struct.pack('<hhHBBI', x, y, 0, how, 0, s.ticks & 0xFFFFFFFF)); s.mmi(0x102FA0A8)

    def tap(s, x, y, ticks=12):
        s.pen(x, y + 7 if y < 262 else y, 0); s.tick(ticks); s.pen(x, y + 7 if y < 262 else y, 1); s.tick(14)

    def button_down(s): s.button = True; s.keys.append((0, 0x17)); s.mmi(0x102E815C, 0)
    def button_long(s): s.keys.append((2, 0x17)); s.mmi(0x102E815C, 0)
    def button_up(s): s.button = False; s.keys.append((1, 0x17)); s.mmi(0x102E815C, 0)
    def menu(s): s.tap(120, 122)            # from the clock to the menu. There the button switches the light off
    def press(s, ticks=20):
        s.button_down()
        if ticks > 541: s.tick(541); s.button_long(); ticks -= 541
        s.tick(ticks); s.button_up(); s.tick(14)

    def start(s):
        """like switching on: until the original has made its home screen (its own function 0x102E13F0). Not run before it: the phone part that calls it"""
        s.boot(); s.tick(200); s.button = s.hold; s.tick(500); s.mmi(0x102E13F0, 0, wait=4000)
    hold = False

    # ---------- what our functions cost ----------
    def measure(s, names):
        """for our functions that the original calls: how often, most bytes of code in one call, deepest stack. And which functions ran at all"""
        s.inside, s.cost, s.low, s.ran = None, {}, MMI_TASK[1], set()
        starts = {s.names[n] & ~1: n for n in names if n in s.names}; lo, hi, lo2, hi2 = (s.names[n] for n in ('owl_head', '__code_end', '__more', '__more_end'))
        def block(uc, a, size, _):
            sp = uc.reg_read(SP)
            if not MMI_TASK[0] <= sp <= MMI_TASK[1]: return
            if sp < s.low: s.low = sp
            if lo <= a < hi or lo2 <= a < hi2: s.ran.add(a)
            if s.inside is None:
                if a in starts: s.inside, s.top, s.back, s.bytes, s.deep = starts[a], sp, s.lr & ~1, size, 0
                return
            s.bytes += size; s.deep = max(s.deep, s.top - sp)
            if a == s.back and sp >= s.top:
                c = s.cost.setdefault(s.inside, [0, 0, 0]); c[0] += 1; c[1] = max(c[1], s.bytes); c[2] = max(c[2], s.deep); s.inside = None
        s.uc.hook_add(unicorn.UC_HOOK_BLOCK, block); s.uc.ctl_flush_tb(); s.slice = max(30, s.slice * 5)        # the PC is slower with this

    def screen(s): return s.mmi(0x1006BB54)

    def same_picture(s):
        """is the glass exactly the picture of our program?"""
        return s.rd(s.names['sheets'], 240 * 284 * 2) == bytes(s.glass)


def names_of(path):
    return {f[2]: int(f[0], 16) for f in (l.split() for l in Path(path).read_text().splitlines()) if len(f) == 3}


OWL, GAME1 = 0xEE01, 0x8AB9                 # number of our screen, and of the original game that entry 1 opened before
HANDLERS = ('tick', 'pen', 'pen_down', 'pen_up', 'pen_gone', 'key', 'entry', 'owl_start')


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True, help='owl.nm of the build')), ('--minutes', dict(type=float, default=3)), ('--seed', dict(type=int, default=1)), ('--chip', dict(type=Path, help='copy of the storage chip, chip.img of linux/bilder')), ('--measure', dict(action='store_true', help='stack and length of our functions, three times slower'))))
    log = open(a.out / 'play.log', 'w'); bad = []

    def say(*x): print(*x, flush=True); print(*x, file=log, flush=True)
    def check(t, ok, more=''): say(('good  ' if ok else 'BAD   ') + t, more); ok or bad.append(t)
    w = Watch(a.image[0].read_bytes(), a.brom.read_bytes(), names_of(a.nm), lambda *x: None); shots = []
    if a.chip: from chip import Chip; Chip(w, a.chip)

    def shot(n): w.png(a.out / f'{len(shots):02d}_{n}.png'); shots.append(n)
    def guard(): return [w.r32(0x1A2B40 + 4 * i) for i in range(4)]
    def open_owl(): w.mmi(0x1042E540, 0); w.tick(40)
    try:
        w.boot(); check('the original reaches its idle task', len(w.tasks()) >= 41, f'{len(w.tasks())} tasks')
        w.tick(200); w.button = False; w.tick(500); shot('original'); check('the original paints', len(w.sent) > 1)
        w.mmi(0x100893B4, 0x9639); w.tick(60)                                       # the power on picture closes, as it does when home comes
        w.stub(0x10408C6C, 0); n = w.mmi(0x1042E5C0)                                # the original fills its list of games. No storage here
        w.mmi(0x10083E48, 5, 0x6D63, 0, 0); w.mmi(0x1007B5AC, 0x6D63, 0)            # the group of this list lies below us
        check('button arrives as key 11 above the list', w.mmi(0x102F9BB8, 18) == 11)
        open_owl(); a.measure and w.measure(HANDLERS); shot('open'); check('entry 1 of the list opens Owl Watch', w.screen() == OWL); check('glass is our picture, all 68160 points', w.same_picture())
        check('failed starts are counted', guard()[2] == 1, guard()[2])
        w.menu(); shot('menu'); check('a tap on the clock', w.same_picture()); before = bytes(w.glass)
        w.tap(60, 60 + 22); shot('tap'); check('a tap changes the page', bytes(w.glass) != before and w.same_picture())
        w.press(); w.press(); w.tick(13300); check('good start after a minute', guard()[2] == 0)
        light = lambda: w.r8(w.r32(0xF008C92C) + 3)
        w.menu(); w.press()
        for _ in range(60):
            if not light(): break
            w.tick(100)
        n = len(w.sent); w.tick(600); check('the light goes off by itself, we send nothing', light() == 0 and len(w.sent) == n, f'light {light()}, {len(w.sent) - n} pictures')
        w.mmi(0x1037A548, 1); w.tick(200); check('light on again, everything is painted', light() == 2 and len(w.sent) > n and w.same_picture())
        # the original on top of us: its own first game
        before = w.screen(); w.mmi(0x1042B084); w.tick(60); shot('covered'); check('a screen of the original covers us', w.screen() != OWL, hex(w.screen()))
        n = len(w.sent); w.tick(400); check('we send nothing while covered', w.names['open'] and w.r32(w.names['open']) == 0)
        w.mmi(0x100893B4, 0x8ABA); w.tick(40); shot('back'); check('we come back and paint everything', w.screen() == OWL and w.same_picture())
        w.menu(); w.press(); check('button works after coming back', w.screen() == OWL and w.same_picture())
        # our own page and leaving
        w.button_down(); w.tick(541); w.button_long(); w.tick(400); shot('page'); w.button_up(); w.tick(14)
        w.tap(120, 65 + 22); check('"Weiter" goes on', w.screen() == OWL and w.same_picture())
        w.button_down(); w.tick(541); w.button_long(); w.tick(400); w.button_up(); w.tick(14); w.tap(120, 123 + 22); w.tick(30)
        check('"Altes Menue" closes Owl Watch', w.screen() != OWL and w.mmi(0x100756DC, 0xEE00) == 0); shot('left')
        open_owl(); shot('again'); check('opens again', w.screen() == OWL and w.same_picture())
        off = []; w.stub(0x1036C508, lambda m: off.append(m.ticks) or 0)             # switching off is only noted, the original does not really do it here
        t = w.ticks; w.button_down(); w.tick(541); w.button_long(); w.tick(1250); w.button_up(); w.tick(14)
        check('holding for 8 seconds asks the original once to switch off', len(off) == 1, f'{[round((x - t) * 0.004615, 1) for x in off]} s')
        w.press()
        # random use
        rnd = random.Random(a.seed); end = w.ticks + int(a.minutes * 60000 / 4.615); k = 0
        if w.screen() != OWL: open_owl()
        while w.ticks < end:
            c = rnd.random(); k += 1
            if c < 0.62: w.tap(rnd.randrange(240), rnd.randrange(284), rnd.randrange(1, 40))
            elif c < 0.80:
                x, y = rnd.randrange(240), rnd.randrange(284); w.pen(x, y, 0)
                for _ in range(rnd.randrange(1, 12)): x = min(239, max(0, x + rnd.randrange(-40, 41))); y = min(283, max(0, y + rnd.randrange(-40, 41))); w.pen(x, y, 2)
                w.pen(x, y, 1)
            elif c < 0.93: w.press(rnd.choice((5, 20, 20, 60)))
            elif c < 0.95: w.button_down(); w.tick(541); w.button_long(); w.tick(rnd.randrange(400)); w.button_up()
            else: w.tick(rnd.randrange(1500))
            if k % 20 == 0:
                w.tick(20)
                if w.screen() != OWL: open_owl()
                else: assert w.r32(w.names['page']) or w.same_picture() , 'glass and picture differ'
            if k % 40 == 0 and len(shots) < 40: shot('random')
        check(f'{a.minutes} minutes of random use, {k} actions', True)
    except Exception as x:
        check('no fault', False, repr(x)); say(w.faults[:3]); shot('fault')
    if not a.measure: say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)
    names = sorted((v & ~1, n) for n, v in w.names.items() if w.names['owl_head'] < v < w.names['__code_end'] or w.names['__more'] <= v < w.names['__more_end'])
    ran = {n for (x, n), (y, _) in zip(names, names[1:] + [(w.names['__code_end'], '')]) if any(x <= b < y for b in w.ran)}
    say('functions that never ran:', ' '.join(n for _, n in names if n not in ran and n[0] != '$' and n[:2] != '__'))
    say(f'stack of the MMI task: lowest {w.low:#x}, {w.low - MMI_TASK[0]} of 6140 bytes never used')
    for n, c in w.cost.items(): say(f'  {n}: {c[0]} calls, at most {c[1]} bytes of code run in one, {c[2]} bytes of stack below the caller')
    say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__':
    sys.exit(main())
