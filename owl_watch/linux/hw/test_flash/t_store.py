"""Settings store of flash.c: every possible moment of a power cut, long use, wrong lengths, wrong chips."""
import os, random
from sim import *

N = 11600                                                       # bytes of settings, any size up to STORE_ROOM works
FREE, FILES, ROOM = 0x3C9000, 0x3D5000, 0x6000 - 20             # as in flash.h


def cases(tmp, img):
    elf, out = os.path.join(tmp, 't.elf'), os.path.join(tmp, 't.bin')
    sh(CC + ['-DFLASH_WRITE', f'-Wl,-T,{HERE}/t.ld', HW + '/flash.c', '-lgcc', '-o', elf]); sh(['arm-none-eabi-objcopy', '-O', 'binary', '-R', '.bss', elf, out])
    sym = {l.split()[2]: int(l.split()[0], 16) for l in sh(['arm-none-eabi-nm', elf]).splitlines() if len(l.split()) == 3}
    code = open(out, 'rb').read()

    class T:
        """flash.c as a library in the emulator"""
        def __init__(s, nor): s.c = Chip(nor); s.c.uc.mem_write(0x20000, code)
        def call(s, f, *a):
            u = s.c.uc
            for r, v in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3), a): u.reg_write(r, v)
            u.reg_write(UC_ARM_REG_SP, 0x3F0000); u.reg_write(UC_ARM_REG_LR, 0x3FFFF0); u.emu_start(sym[f] | 1, 0x3FFFF0)
            if s.c.err: e = s.c.err; s.c.err = None; raise e
            v = u.reg_read(UC_ARM_REG_R0); return v - (1 << 32) if v >> 31 else v
        def save(s, b): s.c.uc.mem_write(0x100000, b); return s.call('store_save', 0x100000, len(b))
        def load(s, n): r = s.call('store_load', 0x100000, n); return bytes(s.c.uc.mem_read(0x100000, n)) if r == 1 else None

    def fresh(nor):
        t = T(nor)
        if t.call('fl_open'): raise RuntimeError('fl_open refuses the simulated chip')
        return t
    R = random.Random(1); nor = Nor(img); t = fresh(nor); v = [b'']

    def first():
        a = R.randbytes(N); empty = t.load(N) is None; ok = t.save(a) == 0 and t.load(N) == a; e = nor.er
        v[0] = a; return empty and ok and t.save(a) == 0 and nor.er == e, 'the second save of the same data erases nothing'
    def many():
        for _ in range(12):
            v[0] = R.randbytes(N)
            if t.save(v[0]) or t.load(N) != v[0]: return False, 'a save got lost'
        w = sorted(nor.wear.values()); return max(w) <= 8, f'erases per 4 KB piece {w}'         # 13 saves so far, alternating between two places
    def sizes():
        ok = t.load(N - 1) is None and t.save(b'x' * (ROOM + 1)) == 5 and t.save(R.randbytes(ROOM)) == 0
        return ok and t.save(v[0]) == 0 and t.load(N) == v[0], f'{ROOM} bytes fit, one more is refused'
    def cuts():
        steps = 0
        while 1:                                                # cut the power at every single erase or write step
            n2 = Nor(nor.d, cut=steps); q = fresh(n2); new = bytes(N - 5) + b'new!!'
            try: done = q.save(new) == 0
            except PowerCut: done = None
            n3 = Nor(n2.d); q = fresh(n3); g = q.load(N)
            if g not in (v[0], new) or done is False or done and g != new: return False, f'settings lost with a cut at step {steps}'
            again = R.randbytes(N)
            if q.save(again) or q.load(N) != again or n2.bad or n3.bad: return False, f'saving does not work after a cut at step {steps} {n2.bad[:2]} {n3.bad[:2]}'
            if done: return steps > 0, f'{steps} steps tried, always the old or the new settings, and saving works again after it'
            steps += 1
    def outside(): return nor.d[:FREE] == img[:FREE] and nor.d[FILES:] == img[FILES:] and not nor.bad, 'only the free 48 KB changed ' + ' '.join(nor.bad[:3])
    def chips():
        got = [T(Nor(img, j)).call('fl_open') for j in (0xC22016, 0x1C3016, 0xC22538, 0xFFFFFF, 0)]
        return got == [0, 2, 2, 2, 2], f'answers {got}, only the first one is known'
    def protected(): n = Nor(img, sr=0x1C); return fresh(n).save(v[0]) == 4 and not n.bad and n.er == 0, 'refused without trying'
    def four(): q = T(Nor(img)); q.c.regs[0xA0140004] |= 1; return q.call('fl_open') == 3, 'refused'

    yield 'save, load, save the same again', first
    yield 'save 12 times more', many
    yield 'wrong and largest length', sizes
    yield 'power cut at every step of a save', cuts
    yield 'nothing else was written', outside
    yield 'unknown flash chips', chips
    yield 'write protected flash', protected
    yield 'four wire mode', four
