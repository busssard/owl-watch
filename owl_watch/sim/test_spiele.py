"""The games in the program for the watch, in an emulator that counts instructions. The time comes from the numbers measured on the real watch
(a halfword of code in the outer memory 120 ns, reading 130, writing 100, inside the chip 5). test_spiele.py DIR_WITH_LINUX_HW LEVEL GAMES"""
import sys, os, struct, subprocess, bisect
from unicorn import *
from unicorn.arm_const import *
d = os.path.abspath(sys.argv[1]); level = int(sys.argv[2]); games = int(sys.argv[3]); o = d + '/build/arm'; os.makedirs(o, exist_ok=True)
F = f'-std=c99 -march=armv5te -mthumb -mthumb-interwork -Os -Wall -Wno-unused-function -ffreestanding -fno-strict-aliasing -DOWL_FREESTANDING -I{d}/core'
def sh(c): subprocess.run(c, shell=True, check=True, cwd=d)
C = 'arm-none-eabi-gcc'
for f in ('gfx', 'font', 'inhalt'): sh(f'{C} {F} -c {d}/core/{f}.c -o {o}/{f}.o')
sh(f'{C} {F} -c {d}/sim/arm_spiele.c -o {o}/owl.o')
# the same places as in linux/hw/main.ld: the drawing code and the division inside the chip, everything else outside, the stack inside
open(o + '/t.ld', 'w').write("""SECTIONS { . = 0x20000; .text : { *(EXCLUDE_FILE(*gfx.o *_divsi3.o *_udivsi3.o) .text*) *(.slow) *(.rodata*) *gfx.o(.text.slow*) }
 .data : { *(.data*) } .bss : { *(EXCLUDE_FILE(*gfx.o) .bss*) *gfx.o(.bss) *gfx.o(.bss.glass) *(COMMON) }
 . = 0x70008000; .fast : { *gfx.o(.text) *(.fastcode) *_divsi3.o(.text*) *_udivsi3.o(.text*) } .fastbss : { *(.bss.fast) } }""")
sh(f'{C} {F} -nostdlib -nostartfiles -Wl,-T,{o}/t.ld -Wl,-e,os_init ' + ' '.join(f'{o}/{f}.o' for f in ('owl', 'gfx', 'font', 'inhalt')) + f' -lgcc -o {o}/watch.elf')
sym = {}; tab = []
for l in subprocess.run(['arm-none-eabi-nm', '-n', f'{o}/watch.elf'], capture_output=True, text=True).stdout.split('\n'):
    q = l.split()
    if len(q) == 3: sym.setdefault(q[2], int(q[0], 16)); tab.append((int(q[0], 16), q[2]))
u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.ctl_set_cpu_model(UC_CPU_ARM_926); u.mem_map(0, 0x400000); u.mem_map(0x70000000, 0x10000); u.mem_map(0xFFF00000, 0x10000); u.mem_map(0xA0000000, 0x1000000)
e = open(f'{o}/watch.elf', 'rb').read(); ph, = struct.unpack_from('<I', e, 28); num, = struct.unpack_from('<H', e, 44)
for k in range(num):
    ty, off, va, _, fs, ms_ = struct.unpack_from('<6I', e, ph + 32 * k)
    if ty == 1 and fs: u.mem_write(va, e[off:off + fs])
n = [0, 0.0]; prof = {}
def blk(uc, a, size, _):
    th = uc.reg_read(UC_ARM_REG_CPSR) >> 5 & 1; k = size // (2 if th else 4); n[0] += k; t = (k + 2) * 5 if a >= 0x70000000 else (k + 2) * (120 if th else 240); n[1] += t
    if '-p' in sys.argv: f = tab[bisect.bisect_right(tab, (a, '~')) - 1][1]; prof[f] = prof.get(f, 0) + t
def mem(uc, acc, a, size, v, _):
    if a < 0x400000: n[1] += 130 if acc == UC_MEM_READ else 100
    else: n[1] += 5
u.hook_add(UC_HOOK_BLOCK, blk); u.hook_add(UC_HOOK_MEM_READ | UC_HOOK_MEM_WRITE, mem)
def call(f, *a):
    n[0] = 0; n[1] = 0.0
    for k, v in enumerate(a): u.reg_write(UC_ARM_REG_R0 + k, v & 0xFFFFFFFF)
    u.reg_write(UC_ARM_REG_SP, 0x7000A000); u.reg_write(UC_ARM_REG_LR, 0xFFF08001); u.emu_start(sym[f] | 1, 0xFFF08000); return u.reg_read(UC_ARM_REG_R0)
sec = 9854 * 86400 + 36000; t = [1000.0]
def tick(): call('os_tick', sec + int(t[0]) // 1000, int(t[0])); r = (n[0], n[1] / 1e6); t[0] += r[1] + 1; call('os_dirty'); return r
call('os_init', 7); tick()
for g in (0, 1):
    worst = (0, 0.0); moves = []; draws = []; falls = []
    for k in range(games):
        call('t_open', g, 1, level); tick(); guard = 0
        while call('t_state') & 15 == 1 and guard < 4000:
            guard += 1; s = call('t_state')
            if not s & 0x50:                               # the child
                p = call('t_child'); call('os_touch', p >> 16, p & 0xFFFF, 1); call('os_touch', p >> 16, p & 0xFFFF, 0); draws.append(tick()); continue
            if not s & 16:                                 # the stone of the child falls
                falls.append(tick()); continue
            one = [0, 0.0, 0]; w = -1
            while call('t_state') & 0x1F == 0x11:      # every tick that looks for a move counts, also while a stone falls
                begins = not call('t_state') & 0x20; r = tick(); w2 = call('t_work')
                if call('t_state') & 0x1F != 0x11: break
                if w2 == w and not begins: t[0] += 40; continue                  # it waits, so that the child can follow
                w = w2; one[0] += r[0]; one[1] += r[1]; one[2] += 1; worst = max(worst, r, key=lambda q: q[1])
            moves.append((one[1], one[0], one[2], call('t_work'), call('t_depth')))
    m = max(moves); mean = [sum(q[i] for q in moves) / len(moves) for i in range(5)]
    print(('Mühle', 'Vier in einer Reihe')[g], 'strength', level, ':', len(moves), 'moves of the watch')
    print('  one tick with thinking: at most %d instructions, %.1f ms' % worst)
    print('  one move, all ticks together: at most %d instructions, %.0f ms in %d ticks (%d positions). Mean %d instructions, %.0f ms, depth %.1f' % (m[1], m[0], m[2], m[3], mean[1], mean[0], mean[4]))
    print('  drawing the page: at most %d instructions, %.1f ms' % max(draws, key=lambda q: q[1]), end='')
    print('; a picture of the falling stone: at most %.1f ms' % max(q[1] for q in falls) if falls else '')
if prof:
    z = sum(prof.values())
    for f, v in sorted(prof.items(), key=lambda q: -q[1])[:16]: print('  %5.1f %% %s' % (100 * v / z, f))
