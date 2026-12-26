#!/usr/bin/env python3
"""A pretend watch for tests: plays the factory loader on a serial line and runs the real ARM files in an emulator (pip install unicorn).
It proves that our files and the tool fit together. It does not prove that the real watch behaves the same.

  FAKE_FINGER=x,y,t    a finger for 1.2 seconds after t seconds. FAKE_FINGER=auto: a finger goes to every cross of test2
  FAKE_DRAW=t,n        a finger draws a circle from second t on, for n seconds
  FAKE_KEY=t  FAKE_GONE=t   press the button, pull the cable after t seconds
  FAKE_MOTION=0        no motion sensor   FAKE_STUCK=1  the camera holds its lines low until it has power
  FAKE_CARD=1          a storage chip and a clock, models from test_drivers.py (needs the compiler). FAKE_CARD=FILE: the chip lies in this file, which is changed
  FAKE_DROP=0.01       lose one byte in so many of the larger pieces from the PC, while the program is being loaded
  FAKE_COUNT=1         with every picture: instructions and memory accesses, and how long the real watch would need for them
  FAKE_SILENT=1        the sound front end has no clock: it forgets what is written
  FAKE_SECONDS, FAKE_LOAD, FAKE_CHIP"""
import os, pty, struct, sys, time, tty
from unicorn import *
from unicorn.arm_const import *

CHIP = int(os.environ.get('FAKE_CHIP', '0x6261'), 16)
DROP = float(os.environ.get('FAKE_DROP', '0'))
master, slave = pty.openpty(); tty.setraw(master); tty.setraw(slave)
print(os.ttyname(slave), flush=True)
out = sys.argv[1]; os.makedirs(out, exist_ok=True)
import random; random.seed(1)
AUTO = os.environ.get('FAKE_FINGER') == 'auto'
FINGER = [] if AUTO else [float(x) for x in os.environ.get('FAKE_FINGER', '').split(',') if x]      # x, y, after how many seconds
DRAW = [float(x) for x in os.environ.get('FAKE_DRAW', '').split(',') if x]
STUCK = int(os.environ.get('FAKE_STUCK', '0'))
cross = [0, 0, 0, 0]                                                                 # the cross on the screen: x, y, since when, when the dot came
KEY = float(os.environ.get('FAKE_KEY', '0'))                                             # press the button after so many seconds
GONE = float(os.environ.get('FAKE_GONE', '0'))                                           # pull the cable after so many seconds
MOTION = int(os.environ.get('FAKE_MOTION', '0xe7'), 16)                              # chip number, 0 = not there

class Slave:
    """an I2C chip that only sees the two wires, like the real one"""
    def __init__(s, sda, scl, addr, regs): s.sda, s.scl, s.addr, s.regs, s.pull, s.on, s.ptr, s.writes = sda, scl, addr, regs, 0, 0, 0, []
    def edge(s, od, oc, d, c):
        if oc and c and od and not d: s.on, s.n, s.sh, s.mode, s.pull = 1, 0, 0, 'addr', 0; return             # start
        if oc and c and not od and d: s.on, s.pull = 0, 0; return                                             # stop
        if not s.on: return
        if not oc and c:                                                                                      # clock up: look
            if s.n < 8 and s.mode != 'read': s.sh = s.sh << 1 | d
            elif s.n == 8 and s.mode == 'read': s.more = not d
            s.n += 1
        elif oc and not c:                                                                                    # clock down: change
            if s.mode == 'read':
                if s.n == 9:
                    if not s.more: s.on = s.pull = 0; return
                    s.n = 0; s.byte = s.get()
                s.pull = 0 if s.n == 8 else 1 - (s.byte >> 7 - s.n & 1); return
            if s.n == 8:
                ok = 1
                if s.mode == 'addr': ok = s.sh >> 1 == s.addr; s.next = 'read' if s.sh & 1 else 'reg'
                elif s.mode == 'reg': s.ptr = s.sh; s.next = 'write'
                else: s.regs[s.ptr] = s.sh; s.writes.append((s.ptr, s.sh)); s.ptr += 1
                if not ok: s.on = 0
                s.pull = ok
            elif s.n == 9:
                s.n = s.sh = 0; s.pull = 0; s.mode = s.next
                if s.mode == 'read': s.byte = s.get(); s.pull = 1 - (s.byte >> 7)
    def get(s): v = 0x0D if s.ptr == 0x33 else s.regs.get(s.ptr, 0); v = v() if callable(v) else v; s.ptr += 1; return v & 255
born = time.time()
def place():
    t = time.time() - born
    if DRAW and DRAW[0] < t < DRAW[0] + DRAW[1] and not cross[2]:
        import math
        return int(120 + 70 * math.cos(t * 4)), int(110 + 60 * math.sin(t * 4))
    if AUTO and cross[2]:
        k = time.time() - cross[2]
        if k > 1.2 and (not cross[3] or time.time() - cross[3] < 0.4): return (cross[0] + 30, cross[1] + 18) if k < 1.35 else (cross[0] + 2, cross[1] - 3 + int(k * 9) % 2)
    if len(FINGER) == 3 and FINGER[2] < t < FINGER[2] + 1.2: return int(FINGER[0]), int(FINGER[1])
def fin(i):
    def f():
        if i == 0: fin.at = place()                      # the chip shows one sample until the number of fingers is read again
        if not fin.at: return 0
        x, y = fin.at; return [1, x >> 8, x, y >> 8, y][i]
    return f
fin.at = None
steps = lambda k: lambda: int((time.time() - born) * 40) >> k
def acc(i):                                              # lying flat, every 12 seconds 3 seconds of shaking
    def f():
        t = time.time() - born; v = [0, 0, -8192]                               # the third axis points into the glass, as on the real watch
        if t % 12 > 9: v = [int(14000 * (1 if int(t * 12) & 1 else -1)), 3000, -8192]
        return (v[i // 2] & 0xFFFF) >> (i % 2 * 8)
    return f
slaves = [Slave(10, 11, 0x15, {0xA7: 0xB6, **{2 + i: fin(i) for i in range(5)}})] + ([Slave(44, 43, 0x12, {0: MOTION, 7: steps(0), 8: steps(8), 14: 0, 13: 0, **{1 + i: acc(i) for i in range(6)}})] if MOTION else [])
gdir, gout, line = [0] * 3, [0] * 3, {}
def level(p):
    if gdir[p >> 5] >> p % 32 & 1: return gout[p >> 5] >> p % 32 & 1
    if STUCK and p in (43, 44) and not regs.get(0xA0700130, 0) & 1: return 0
    return 0 if any(q.pull and p == q.sda for q in slaves) else 1
def wires():
    for q in slaves:
        for _ in range(2):
            new = (level(q.sda), level(q.scl)); old = line.get(q, (1, 1))
            if new != old: line[q] = new; q.edge(old[0], old[1], *new)
def rd(n):
    b = b''
    while len(b) < n: b += os.read(master, n - len(b))
    return b
def wr(b): os.write(master, b)
def u32(): return struct.unpack('>I', rd(4))[0]
def echo(n): b = rd(n); wr(b); return struct.unpack('>I', b.rjust(4, b'\0'))[0]

uc = Uc(UC_ARCH_ARM, UC_MODE_ARM); uc.ctl_set_cpu_model(UC_CPU_ARM_926)
uc.mem_map(0x00000000, 0x400000); uc.mem_map(0x10000000, 0x400000); uc.mem_map(0x1FFFF000, 0x1000); uc.mem_map(0x70000000, 0x10000); uc.mem_map(0xFFF00000, 0x10000)
uc.mem_write(0x10000000, bytes((i * 7 + (i >> 8)) & 255 for i in range(0x400000)))
T, U, P = 0xFFF03000, 0xFFF03030, 0xFFF03060
uc.mem_write(P, struct.pack('<II', T, U)); uc.mem_write(0xFFF01794, b'\x00\xb5\x00\xbd')       # push {lr}, pop {pc}
names = ['recv8', 'send8', 'recv16', 'send16', 'recv32', 'send32', 'recv_buf', 'send_buf']
for i, n in enumerate(names):
    uc.mem_write(0xFFF04000 + i * 16, b'\x1e\xff\x2f\xe1'); uc.mem_write(U + 16 + i * 4, struct.pack('<I', 0xFFF04000 + i * 16))
for i in range(12): uc.mem_write(T + i * 4, struct.pack('<I', 0xFFF05000))
regs, pend, lcd = {0xA0700A80: 0xC010, 0xA0700A28: 0x10, 0xA0700A00: 0x20, 0xA0700A24: 0x10}, bytearray(), {'cmd': 0, 'n': 0, 'win': [0, 239, 0, 283], 'pos': 0, 'par': [], 'on': 0, 'awake': 0, 'bpp': 0, 'frames': 0}
panel = bytearray(240 * 320 * 2); t0 = time.time()
loading, lost = [1], [0]
def got():
    b = os.read(master, 4096)
    if loading[0] and DROP and len(b) > 200 and random.random() < DROP: k = random.randrange(20, len(b)); b = b[:k] + b[k + 1:]; lost[0] += 1
    return b
def ev_poll():
    import select
    while select.select([master], [], [], 0)[0]: pend.extend(got())
def take(n):
    while len(pend) < n: pend.extend(got())
    b = bytes(pend[:n]); del pend[:n]; return b
def brom(u, addr, size, _):
    i = (addr - 0xFFF04000) // 16; r0 = u.reg_read(UC_ARM_REG_R0)
    if i in (0, 2, 4):
        n = {0: 1, 2: 2, 4: 4}[i]; u.reg_write(UC_ARM_REG_R0, int.from_bytes(take(n), 'big')); u.mem_write(0x700048F0, struct.pack('<I', len(pend)))
    elif i in (1, 3, 5): n = {1: 1, 3: 2, 5: 4}[i]; wr((r0 & (1 << 8 * n) - 1).to_bytes(n, 'big'))
    elif i == 7: wr(bytes(u.mem_read(r0, u.reg_read(UC_ARM_REG_R1))))
uc.hook_add(UC_HOOK_CODE, brom, begin=0xFFF04000, end=0xFFF0407F)
if os.environ.get('FAKE_COUNT'):
    # Nanoseconds, from what test2 measured on the real watch on 25 Dec 2026 (217 ms for a page, 126 and 18.3 ms for the stripes, 9.4 ms for a question to
    # the touch chip). With these numbers the program of that day needs 217, 117, 17.8 and 9.2 ms. A word costs as much as a byte, a branch two instructions more
    cnt, COST, ahead = {'psram': 0, 'fast': 0, 'read': 0, 'write': 0, 'registers': 0}, {'psram': 120, 'fast': 5, 'read': 130, 'write': 100, 'registers': 65}, [0]
    def cblock(u, a, size, _):
        cnt['fast' if a >= 0x70000000 else 'psram'] += (size >> 1 if u.reg_read(UC_ARM_REG_CPSR) & 0x20 else size >> 2) + (2 if a != ahead[0] else 0); ahead[0] = a + size
    def cdata(u, acc, a, size, v, _): cnt['write' if acc == UC_MEM_WRITE else 'read'] += 1
    def cregs(u, acc, a, size, v, _): cnt['registers'] += 1
    uc.hook_add(UC_HOOK_BLOCK, cblock, begin=0, end=0x7FFFFFFF); uc.hook_add(UC_HOOK_MEM_READ | UC_HOOK_MEM_WRITE, cdata, begin=0, end=0x3FFFFF); uc.hook_add(UC_HOOK_MEM_READ | UC_HOOK_MEM_WRITE, cregs, begin=0xA0000000, end=0xA0FFFFFF)
def service(u, addr, size, _): loading[0] = 0; ev_poll(); u.mem_write(0x700048F0, struct.pack('<I', len(pend)))
uc.hook_add(UC_HOOK_CODE, service, begin=0xFFF01794, end=0xFFF01795)
def save():
    from PIL import Image
    im = Image.new('RGB', (240, 284)); px = im.load(); y0 = 0
    for y in range(284):
        for x in range(240):
            c = panel[(y * 240 + x) * 2] << 8 | panel[(y * 240 + x) * 2 + 1]; px[x, y] = ((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31)
    im.save(f'{out}/lcd_{lcd["frames"]:02d}.png')
card = None
if os.environ.get('FAKE_CARD'):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import test_drivers as td
    card = td.Watch.__new__(td.Watch); card.card, card.now, card.frozen, card.faults, card.reg = td.Card(0x770000, big=True), 0, False, [], {}
    card.fifo, card.todo, card.cmdsta, card.datsta, card.busy, card.resp, card.into, card.hush, card.crc = [], [], 0, 0, 0, 0, None, False, False
    if os.path.exists(os.environ['FAKE_CARD']): import fake_writer; card.__class__ = fake_writer.Slot; card.card = fake_writer.Chip(os.environ['FAKE_CARD'])
    card.rtc_open(int(time.time()) - 946684800 + 60); card.card.data[0] = bytes(range(256)) + bytes(254) + b'\x55\xaa'
CARD = lambda a: card and (0xA0130000 <= a < 0xA0130100 or 0xA0710000 <= a < 0xA0710100 or a in (0xA07001C0, 0xA0010324, 0xA0010314) or 0xA0020C30 <= a <= 0xA0020C4F)
# the I2C block of the chip, only what a23.c uses
iic = {'tx': [], 'rx': []}
def block(a, v):
    if a == 0xA0120000: iic['tx'].append(v & 255)
    if a == 0xA0120038: iic['tx'] = []
    if a == 0xA0120024:
        to = regs.get(0xA0120004, 0); q = [q for q in slaves if q.sda == 44 and q.addr == to >> 1 & 127]; on = regs.get(0xA0010324, 0) & 0x40 and not (STUCK and not regs.get(0xA0700130, 0) & 1)
        regs[0xA012000C] = 1 if q and on else 2
        if q and on and to & 1:
            for _ in range(regs[0xA0120014]): iic['rx'].append(q[0].get())
        elif q and on:
            q[0].ptr = iic['tx'][0]
            for v in iic['tx'][1:]: q[0].regs[q[0].ptr] = v; q[0].writes.append((q[0].ptr, v)); q[0].ptr += 1
def m_read(u, off, size, _):
    a = 0xA0000000 + off
    if CARD(a): card.now = max(card.now + 1, int((time.time() - t0) * 32768)); return card.read(a)
    if a == 0xA0120000: return iic['rx'].pop(0) if iic['rx'] else 0
    if a == 0xA0180104: return int((time.time() - t0) * 32768) & 0xFFFFFFFF
    if a == 0xA0050090: v = regs.get(a, 0); return v | 0x80 if v >> 28 == 3 else v & ~0x80
    if 0xA0020400 <= a < 0xA0020430: b = (a >> 4) & 3; return sum(level(b * 32 + i) << i for i in range(32))
    if a == 0xA0050318: return 2                        # memory self test finished without a fault
    if a == 0xA0730048: return 0 if KEY and KEY < time.time() - born < KEY + 0.5 else 1                                # bit 0: the same key
    if a == 0xA0700A80: return regs[a] & 0x7FFF if KEY and KEY < time.time() - born < KEY + 0.5 else regs[a]       # bit 15: power key, 0 = pressed
    if a == 0xA0700A00: return regs[a] & ~0x20 if GONE and time.time() - born > GONE else regs[a]                       # bit 5: cable
    if a == 0xA0790010: return 700                      # 700 of 1023 is 3.83 V
    if 0xA00D0004 <= a <= 0xA00D0014: return 0xFFFF
    return regs.get(a, 0)
# the sound part: every write goes to sound.txt with its time in ms, in the order it comes
sound = []; SILENT = int(os.environ.get('FAKE_SILENT', '0'))
SOUND = lambda a: a >> 12 == 0xA0720 or a >> 8 == 0xA0700D or a == 0xA001022C
def m_write(u, off, size, v, _):
    a = 0xA0000000 + off; regs[a] = v if a != 0xA012000C else 0
    if SOUND(a): sound.append((time.time() - t0, a, v))
    if CARD(a): card.write(a, v, size); return
    if a >> 12 == 0xA0120: block(a, v)
    if a == 0xA003001C and v == 0x1209: print('RESTART into the old software', flush=True); u.emu_stop()
    for base, reg in ((0xA0020000, gdir), (0xA0020300, gout)):
        if base <= a < base + 0x30 and a & 15 in (4, 8): reg[a >> 4 & 3] = reg[a >> 4 & 3] | v if a & 4 else reg[a >> 4 & 3] & ~v; wires()
    if a == 0xA0450F80:
        dc = regs.get(0xA0020C60, 0) >> 4 & 15; assert dc == 1, 'command line of the panel is not connected'
        lcd.update(cmd=v, par=[], pos=0)
        if v == 0x11: lcd['awake'] = 1
        if v == 0x29: lcd['on'] = 1
    elif a == 0xA0450F90:
        c = lcd['cmd']
        if c == 0x2C:
            x0, x1, yy0, yy1 = lcd['win']; w = x1 - x0 + 1; k = lcd['pos'] // 2; i = ((yy0 + k // w) * 240 + x0 + k % w) * 2 + lcd['pos'] % 2
            if i < len(panel): panel[i] = v & 255
            lcd['pos'] += 1
            if lcd['pos'] == w * (yy1 - yy0 + 1) * 2:
                if w == 49 and yy1 - yy0 == 2: cross[:] = [x0 + 24, yy0 + 1, time.time(), 0]
                if w == 9 and yy1 - yy0 == 8: cross[3] = time.time()
                lcd['parts'] = lcd.get('parts', 0) + 1
                if w * (yy1 - yy0 + 1) < 5000: return
                lcd['frames'] += 1; os.environ.get('FAKE_COUNT') and print('picture', lcd['frames'], 'so far', cnt, f'= {sum(cnt[k] * COST[k] for k in cnt) / 1e6:.0f} ms', flush=True); assert lcd['awake'] and lcd['on'] and lcd['bpp'] == 0x05, 'panel not switched on correctly'; save()
        else:
            lcd['par'].append(v & 255)
            if c == 0x3A: lcd['bpp'] = v & 255
            if c in (0x2A, 0x2B) and len(lcd['par']) == 4: q = lcd['par']; k = 0 if c == 0x2A else 2; lcd['win'][k:k + 2] = [q[0] << 8 | q[1], q[2] << 8 | q[3]]
uc.mmio_map(0xA0000000, 0x1000000, m_read, None, m_write, None)
def s_read(u, off, size, _): return regs.get(0x82000000 + off, 0)
def s_write(u, off, size, v, _):
    a = 0x82000000 + off; sound.append((time.time() - t0, a, v))
    if a == 0x82C00018: regs[0x82C00008] = regs.get(0x82C00008, 0x100) | v                  # clock gates: set, clear
    elif a == 0x82C00028: regs[0x82C00008] = regs.get(0x82C00008, 0x100) & ~v
    elif not SILENT: regs[a] = v
uc.mmio_map(0x82000000, 0x1000000, s_read, None, s_write, None)

def loader():
    import signal; signal.alarm(int(os.environ.get('FAKE_LOAD', '60')))      # nobody talks to us: end
    want, k = b'\xa0\x0a\x50\x05', 0
    while k < 4:                                          # a0 begins the greeting again
        c = rd(1)[0]; k = 0 if c == 0xA0 else k
        if c == want[k]: wr(bytes([c ^ 0xFF])); k += 1
    while True:
        c = rd(1); wr(c); c = c[0]                       # the A23 repeats fd too, but then stays silent
        if c == 0xD0: a, n = echo(4), echo(4); wr(b'\0\0' + struct.pack('>H', CHIP if a == 0x80000008 else regs.get(a, 0) & 0xFFFF) + b'\0\0')
        elif c == 0xD2: a, n = echo(4), echo(4); wr(b'\0\0'); regs[a] = echo(2); wr(b'\0\0')
        elif c in (0xD1, 0xD4):
            a, n = echo(4), echo(4); wr(b'\0\0')
            for i in range(n):
                if c == 0xD1:
                    base = 0x10000000 if a + i * 4 < 0x400000 and regs.get(0xA0510000, 0) & 2 else 0
                    v = regs.get(a, 0) if a >= 0xA0000000 else struct.unpack('<I', uc.mem_read(base + a + i * 4, 4))[0]; wr(struct.pack('>I', v))
                else: regs[a + i * 4] = echo(4)
            wr(b'\0\0')
        elif c == 0xD7:
            a, n, _ = echo(4), echo(4), echo(4); wr(b'\0\0'); d = rd(n); uc.mem_write(a, d); x = 0
            for i in range(0, n, 2): x ^= d[i] | d[i + 1] << 8
            wr(struct.pack('>HH', x, 0))
        elif c == 0xD5: a = echo(4); wr(b'\0\0'); signal.alarm(0); return a
start = loader(); uc.reg_write(UC_ARM_REG_SP, 0x70007F00)
try: uc.emu_start(start, 0, timeout=int(float(os.environ.get('FAKE_SECONDS', '40')) * 1e6))
except UcError as e: print('CRASH', e, hex(uc.reg_read(UC_ARM_REG_PC)), hex(uc.reg_read(UC_ARM_REG_LR)), flush=True); sys.exit(1)
print('frames', lcd['frames'], 'of', lcd.get('parts', 0), 'parts sent. Bytes lost on purpose:', lost[0], flush=True)
if lcd.get('parts'): save()
print('power chip', ' '.join(f'{a & 0xFFF:03x}={v:04x}' for a, v in sorted(regs.items()) if a >> 12 == 0xA0700), flush=True)
if sound: open(f'{out}/sound.txt', 'w').write(''.join(f'{t * 1000:.1f} {a:08x} {v:04x}\n' for t, a, v in sound)); print('sound', len(sound), 'writes, amplifier', 'ON' if regs.get(0xA0700D00, 0) & 1 else 'off', 'at the end', flush=True)
for q in slaves: print(hex(q.addr), 'got', ' '.join(f'{a:02x}={v:02x}' for a, v in q.writes), flush=True)
