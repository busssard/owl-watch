#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Does the guard owl_alive() restart a watch that does not hang? It did until 26 December 2026.

The function of the original that counts ticks (0x1008D550) divides a free running clock of microseconds. The timer that calls the guard comes with the interrupt of the
kernel. The two are not in step. So one of our functions can begin in the same tick just before the guard looks. It notes "ticks | 1", which may be one more than now, and
"now - then" is -1. Without a sign that is more than four seconds: the watch restarts, and the original stays. A game gave many chances, 25 pictures and up to 100 touches a second.

Here the guard is called with every interrupt instead of once in 435 while games are played, and
  --mode seen     nothing is forced. How often does it happen by itself? With the clock of machine.py it is rare: 1 in 4306 and 1 in 11739 looks
  --mode force    (default) each look inside of one of our functions sees this case
That a real hang still restarts the watch is tested by hang.py.

  python3 guard.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER [--secs 30] [--mode force]"""
import calendar, collections, random, sys, time
from home import *
from speaker import Speaker

AUTO, R4 = 0x1A2B80, unicorn.arm_const.UC_ARM_REG_R4


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True)), ('--secs', dict(type=float, default=30)), ('--mode', dict(default='force', choices=('force', 'seen'))))); names = names_of(a.nm); bad = []
    def check(t, ok, more=''): print(('  good  ' if ok else '  BAD   ') + t, more, flush=True); ok or bad.append(t)
    w = Watch(a.image[0].read_bytes(), a.brom.read_bytes(), names); w.exceptions = True; w.spk = Speaker(w); w.epoch = calendar.timegm((2027, 1, 13, 15, 10, 0)); w.start(); w.tick(150)
    if w.screen() == ALARM: w.tap(45, 267); w.tick(60)
    w.stub(0x10408C6C, 0); w.mmi(0x1042E5C0); w.mmi(0x1042E540, 0); w.tick(60)
    f = names['owl_alive']; code = w.rd(f, 0x30); at = f + next(i for i in range(0, 0x30, 2) if code[i:i + 2] == b'\x98\x47') + 2; calls, seen = [0], collections.Counter()      # behind the call of the counter: r0 now, r4 then
    def look():
        now, then = w.uc.reg_read(R[0]), w.uc.reg_read(R4); d = (now - then) & 0xFFFFFFFF; d -= (d >> 31) << 32
        if a.mode == 'force' and d < 100: w.uc.reg_write(R4, now + 1); d = -1
        seen[d] += 1
    w.at(f, lambda: calls.__setitem__(0, calls[0] + 1)); w.at(at, look)
    while not w.idle: w.tick()
    sp = w.sp; old = w.r32(sp); w.w32(sp, 1); w.guest(0x1008D4E1, w.r32(AUTO + 20), f | 1, 0, 1); w.w32(sp, old)          # the same timer, but every tick
    rnd, end, t0, n = random.Random(1), time.time() + a.secs, w.ticks, 0
    try:
        while time.time() < end:
            w.menu(); w.tap(60, 82) if rnd.random() < .5 else w.tap(180, 202)
            for _ in range(12): w.tap(rnd.randrange(240), rnd.randrange(284), rnd.randrange(1, 12)); w.tick(rnd.randrange(40)); n += 1
            if w.screen() != OWL: w.mmi(0x1042E540, 0); w.tick(20)
            w.press()
        check('no restart without a hang', True, f'{n} touches')
    except Restart as x: check('no restart without a hang', False, f'after {n} touches and {(w.ticks - t0) * 0.004615:.1f} s: {str(x)[:60]}')
    k = calls[0]; check('the guard was called much more often than once in 435 ticks', k > 0.3 * (w.ticks - t0), f'{k} times in {w.ticks - t0} ticks'); check('the case was really there', a.mode == 'seen' or seen[-1] > 0, f'{seen[-1]} times one tick ahead, {sum(seen.values())} looks inside of our functions')
    print('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__': sys.exit(main())
