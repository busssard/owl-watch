"""MT6261 with a flash behind its SFI block that follows the rules of a real one, a made up flash image, and the build of the helpers."""
import hashlib, os, random, struct, subprocess
from unicorn import *
from unicorn.arm_const import *

HERE = os.path.dirname(os.path.realpath(__file__)); HW = os.path.dirname(HERE); LINUX = os.path.dirname(HW)
CC = 'arm-none-eabi-gcc -std=c99 -march=armv5te -mthumb -mthumb-interwork -Os -ffreestanding -fno-strict-aliasing -nostdlib -nostartfiles'.split()


def sh(cmd, **env):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=dict(os.environ, **env))
    if r.returncode: raise SystemExit(f'Building failed: {" ".join(cmd)}\n{r.stdout}')
    return r.stdout


def image():
    """4 MB with the map of flash_plan.md and noise as content. Nothing in it comes from a real watch, there is no IMEI"""
    d = bytearray(b'\xff' * 0x400000)
    def fill(a, b): d[a:b] = hashlib.shake_128(b'owl watch test %x' % a).digest(b - a)
    def put(a, b): d[a:a + len(b)] = b
    for a, b in ((0x800, 0x235C), (0x2400, 0x9BC4), (0xA000, 0x1DD9E0), (0x1DDDE0, 0x3C8F2C), (0x3D5000, 0x400000)): fill(a, b)      # 0x3C9000 to 0x3D5000 stays free
    put(0, b'SF_BOOT\0' + struct.pack('<III', 0, 1, 0x200)); put(0x200, b'BRLYT\0\0\0' + struct.pack('<III', 1, 0x800, 0x9BC4))
    for a, n in ((0x800, 0x1B5C), (0x2400, 0x77C4), (0xA000, 0x1D39E0), (0x1DDDE0, 0x1EB14C)): put(a, b'MMM\x01' + struct.pack('<I', 0x38) + b'FILE_INFO\0\0\0' + struct.pack('<I', n))
    for i, name in enumerate((b'NVD_IMEI', b'CALIBRAT', b'NVD_CORE', b'NVD_DATA')): put(0x3D6000 + i * 0x4000, name + b' made up for a test, no number in here')
    return bytes(d)


class PowerCut(Exception): pass


class Nor:
    """the flash chip. bad collects every broken rule, cut = power goes away at this erase or write step"""
    def __init__(s, data, jid=0xC22536, sr=0, cut=None):
        s.d = bytearray(data); s.id = jid; s.sr = sr; s.wel = 0; s.busy = 0; s.bad = []; s.er = s.pp = 0; s.cut = cut; s.step = lambda n: None; s.steps = 0; s.rng = random.Random(5); s.wear = {}
    def op(s, o, m):
        c = o[0]; a = int.from_bytes(o[1:4], 'big') if len(o) >= 4 else 0
        if s.busy and c != 5: s.bad.append(f'cmd {c:02x} while busy'); return b'\xff' * m
        if c == 0x9F: return s.id.to_bytes(3, 'big')[:m].ljust(m, b'\0')
        if c == 5:
            if s.busy: s.busy -= 1; return bytes([s.sr | 3]) * m
            return bytes([s.sr | s.wel << 1]) * m
        if c == 6: s.wel = 1; return b''
        if c == 3: return bytes(s.d[(a + i) % len(s.d)] for i in range(m))
        if c in (0x20, 2):
            if not s.wel: s.bad.append('no write enable'); return b''
            s.wel = 0; s.steps += 1; s.step(s.steps)
            if s.sr & 0x3C: s.bad.append('write to protected'); return b''
            if s.cut is not None:
                s.cut -= 1
                if s.cut < 0:                                   # power goes away in the middle: part done, rest undefined
                    if c == 0x20:
                        for i in range(4096): s.d[(a & ~4095) + i] |= s.rng.randrange(256)
                    else:
                        k = s.rng.randrange(len(o) - 4 + 1)
                        for i, b in enumerate(o[4:4 + k]): s.d[a + i] &= b | s.rng.randrange(256)
                    raise PowerCut
            if c == 0x20:
                a &= ~4095; s.d[a:a + 4096] = b'\xff' * 4096; s.er += 1; s.wear[a] = s.wear.get(a, 0) + 1; s.busy = 5
            else:
                pg = a & ~255; s.pp += 1; s.busy = 2
                if (a & 255) + len(o) - 4 > 256: s.bad.append('page wrap')
                for i, b in enumerate(o[4:]):
                    q = pg | (a + i) & 255
                    if b & ~s.d[q]: s.bad.append(f'0 to 1 at {q:x}')
                    s.d[q] &= b
            return b''
        s.bad.append(f'unknown {c:02x}'); return b'\xff' * m


# power chip: (before, after). After = measured on the watch behind loader.c on 25 Dec 2026, before = the same with download mode and charging on
POWER = {0xA0700A80: (0xC010, 0xC008), 0xA0700A28: (0x8010, 0x4010), 0xA0700A00: (0xF27A, 0xF262), 0xA0700A04: (0x1033, 0x1030), 0xA0700A08: (0x000D, 0x0000)}


class Chip:
    """processor, memory and the SFI registers 0xA0140000, enough for flash.c and flashload.c"""
    def __init__(s, nor):
        s.nor = nor; s.regs = {0xA0140008: 0x100, 0xA0140044: 0, 0xA0140004: 0x03000000, **{a: v[0] for a, v in POWER.items()}}; s.gp = bytearray(160); s.mac = 0; s.err = None; s.t = 0; s.wrote = set(); s.unplugged = s.restarted = False
        s.uc = u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.ctl_set_cpu_model(UC_CPU_ARM_926)
        u.mem_map(0, 0x400000); u.mem_map(0x70000000, 0x10000); u.mem_map(0xFFF00000, 0x10000)
        u.mmio_map(0xA0000000, 0x1000000, s.r, None, s.w, None)
    def r(s, u, o, n, _):
        a = 0xA0000000 + o
        if a == 0xA0180104: s.t += 1; return s.t // 8
        if a == 0xA0140000: return s.mac
        if a == 0xA0140044: v = s.regs[a]; return v | (1 << 13 if v >> 9 & 1 else 0)
        if 0xA0140800 <= a < 0xA01408A0: k = a - 0xA0140800; return int.from_bytes(s.gp[k:k + n], 'little')
        if a == 0xA0790010: return s.regs.get('adc', 710)
        if a & ~3 == 0xA01C0108: return s.regs.get('fuse', 0) >> (a & 3) * 8 & (1 << 8 * n) - 1       # one word of 32 bits
        if a == 0xA0700A00 and s.unplugged: return s.regs[a] & ~0x20
        return s.regs.get(a, 0)
    def w(s, u, o, n, v, _):
        a = 0xA0000000 + o; s.wrote.add(a)
        if a == 0xA003001C and v == 0x1209: s.restarted = True; u.emu_stop(); return
        if 0xA0140800 <= a < 0xA01408A0: k = a - 0xA0140800; s.gp[k:k + n] = v.to_bytes(n, 'little'); return
        if a == 0xA0140000:
            if v & 4 and not s.mac & 4:
                if not v & 8: s.nor.bad.append('trigger without MAC')
                if not s.regs[0xA0140044] >> 9 & 1: s.nor.bad.append('memory window not blocked')
                if v & 0x10: s.nor.bad.append('four wires')
                ol, il = s.regs[0xA0140010], s.regs[0xA0140014]
                if ol + il > 160: s.nor.bad.append('exchange memory overflow')
                try: q = s.nor.op(bytes(s.gp[:ol]), il)
                except PowerCut as e: s.err = e; u.emu_stop(); return
                s.gp[ol:ol + il] = q; v |= 2
            if not v & 4: v &= ~2
            s.mac = v & ~1; return
        s.regs[a] = v
