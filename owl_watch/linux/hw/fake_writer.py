#!/usr/bin/env python3
"""A pretend watch in which sdwrite.bin is already running, for tests of linux/buecher. Prints the name of a serial line, then answers there.

  python3 fake_writer.py CHIP.img              CHIP.img is changed, so give it a copy

  BROM=brom.bin   the fixed memory of the chip (re-mt6261). Its own USB functions run then, on a model of the USB block. Without it our simple functions are used,
                  as with a chip that has another fixed memory
  CUT=n           the power goes off after n written blocks         BADWRITE=n    block number n is stored wrong, once
  NOMANY=1        writing many blocks at once fails                 LOSE=n        one byte in n from the PC is lost
  LOG=file        the number of every block that is written, in this order"""
import mmap, os, pty, random, select, signal, struct, sys, time, tty
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_drivers as td
from unicorn import *
from unicorn.arm_const import *

env = lambda n: int(os.environ.get(n, '0'))
HERE = os.path.dirname(os.path.abspath(__file__)); PROG = os.environ.get('SD_BIN', os.path.join(HERE, '../bin')) + '/sdwrite.bin'


class Chip(td.Card):
    """the storage chip in a file, with commands for many blocks"""
    def __init__(s, path):
        f = open(path, 'r+b'); s.img = mmap.mmap(f.fileno(), 0); super().__init__(len(s.img) // 512, big=False); s.many, s.count, s.out = False, 0, open(os.environ['LOG'], 'w') if 'LOG' in os.environ else None
    def block(s, i): return s.img[i * 512:i * 512 + 512]
    def store(s, i, d):
        s.count += 1
        if s.count == env('BADWRITE'): d = bytes([d[0] ^ 1]) + d[1:]
        s.img[i * 512:i * 512 + 512] = d
        if s.out: s.out.write(f'{i}\n'); s.out.flush()
        if s.count == env('CUT'): s.img.flush(); os._exit(9)
    def command(s, n, arg):
        if n in (18, 25) and s.state == 4:
            s.log.append(n); s.app = False
            if n == 25 and env('NOMANY'): return s.bad()
            a = super().command(n - 1, arg); s.many = s.state in (5, 6); return a
        if n == 12: s.many = False
        return super().command(n, arg)


class Slot(td.Watch):
    """the memory card block of the chip (td.Watch) with many blocks at once"""
    def __init__(s, card):
        s.card, s.now, s.frozen, s.faults, s.reg = card, 0, False, [], {}
        s.fifo, s.todo, s.cmdsta, s.datsta, s.busy, s.resp, s.into, s.hush, s.crc = [], [], 0, 0, 0, 0, None, False, False
    def fill(s): s.todo = list(struct.unpack('<128I', s.card.block(s.card.at))); s.card.at += 1
    def msdc_read(s, o):
        v = super().msdc_read(o)
        if o == 0x44 and v & 1 and s.card.many and s.card.state == 5 and not s.todo and not s.fifo: s.fill()
        return v
    def send(s, w):
        n = w & 63; super().send(w if n not in (18, 25) else w); c = s.card
        if s.cmdsta != 1: return
        if n == 17: s.todo = []; s.fill()
        if n == 18 and c.many: s.todo = []; s.fifo = []; s.datsta = 0; s.fill(); s.want(w, 2, 0)
        if n == 25 and c.many: s.into, s.datsta = [], 0; s.want(w, 2, 1)
        if n == 12: s.into = None; s.todo = []; s.busy = s.now + 60
    def want(s, w, kind, write):
        if w >> 11 & 3 != kind or w >> 13 & 1 != write: s.faults.append(f'wrong data setting {w:#x}')
    def arrived(s):
        if len(s.into) < 128: return
        c, d = s.card, struct.pack('<128I', *s.into); c.store(c.at, d); s.datsta |= 1
        if c.many: c.at += 1; s.into = []
        else: s.into = None; c.state = 7; s.busy = s.now + 60


def main():
    master, slave = pty.openpty(); tty.setraw(master); tty.setraw(slave)
    card = Chip(sys.argv[1]); slot = Slot(card); real = os.environ.get('BROM'); lose = env('LOSE'); t0 = time.time(); random.seed(3)
    uc = Uc(UC_ARCH_ARM, UC_MODE_ARM); uc.ctl_set_cpu_model(UC_CPU_ARM_926)
    uc.mem_map(0, 0x400000); uc.mem_map(0x70000000, 0x20000); uc.mem_map(0xFFF00000, 0x10000); uc.mem_write(0x20000, open(PROG, 'rb').read())
    regs, pend, usb = {0xA0700A00: 0x20, 0xA0700A04: 0}, bytearray(), {'ep': 0, 'in': b'', 'out': bytearray(), 'tx': 0}
    def more(wait=0):
        if len(pend) < 70000 and select.select([master], [], [], wait)[0]:
            b = os.read(master, 65536)
            if lose and len(b) > 100: b = bytes(x for x in b if random.randrange(lose))
            pend.extend(b)
    if real:
        uc.mem_write(0xFFF00000, open(real, 'rb').read()); V = 0x70003000                   # what the start of the fixed memory has prepared: numbers of the two pipes and who is told
        for a, v in ((V, 1), (V + 4, 1), (0x700041A8, V), (0x700041AC, V + 4), (0x700048F0, 0), (0x700040BC + 0x14, V + 0x21), (0x700040BC + 0x20, 0xFFF01F73)): uc.mem_write(a, struct.pack('<I', v))
        uc.mem_write(V + 0x20, bytes.fromhex('0149012008707047') + struct.pack('<I', 0x70004194))         # "it is sent": *0x70004194 = 1
    else: uc.mem_write(0xFFF01794, b'\x00\xb5\x00\xbd')
    U, F = 0x70002000, 0xFFF0A000                                                           # our functions for recv8, send8 and so on. With the real memory only recv8, for a packet that the loader has fetched
    for i in range(8): uc.mem_write(U + 16 + 4 * i, struct.pack('<I', F + 16 * i)); uc.mem_write(F + 16 * i, b'\x1e\xff\x2f\xe1')
    def functions(u, a, n, _):
        i, r0 = (a - F) // 16, u.reg_read(UC_ARM_REG_R0)
        if i == 0:
            if real:
                k = struct.unpack('<I', u.mem_read(0x700048F0, 4))[0]; at = struct.unpack('<I', u.mem_read(0x70004190, 4))[0]; b = u.mem_read(0x700048F4 + at, 1)[0]; at += 1
                if at >= k: k = at = 0
                u.mem_write(0x700048F0, struct.pack('<I', k)); u.mem_write(0x70004190, struct.pack('<I', at)); u.reg_write(UC_ARM_REG_R0, b); return
            while not pend: more(.05)
            u.reg_write(UC_ARM_REG_R0, pend.pop(0)); u.mem_write(0x700048F0, struct.pack('<I', len(pend)))
        elif i == 7: os.write(master, bytes(u.mem_read(r0, u.reg_read(UC_ARM_REG_R1))))
    uc.hook_add(UC_HOOK_CODE, functions, begin=F, end=F + 127)
    if not real: uc.hook_add(UC_HOOK_CODE, lambda u, *_: (more(.002), u.mem_write(0x700048F0, struct.pack('<I', len(pend)))), begin=0xFFF01794, end=0xFFF01795)
    CARD = lambda a: 0xA0130000 <= a < 0xA0130100 or 0xA0020C30 <= a <= 0xA0020C4F or a in (0xA07001C0, 0xA0010324, 0xA0010314)
    trouble = []
    def read(u, off, n, _):
        a = 0xA0000000 + off
        if CARD(a): slot.now = max(slot.now + 1, int((time.time() - t0) * 32768)); return slot.read(a)
        if a == 0xA0180104: return int((time.time() - t0) * 32768) & 0xFFFFFFFF
        if a >> 12 == 0xA0900:
            o = a & 0xFFF
            if o == 2: v, usb['tx'] = usb['tx'], 0; return v
            if o == 4: return 0
            if o == 0x14:
                if not usb['in']:
                    if not pend: usb['idle'] = usb.get('idle', 0) + 1; more(.002 if usb['idle'] > 200 else 0)
                    if pend: usb['idle'] = 0; usb['in'] = bytes(pend[:64]); del pend[:64]; usb['n'] = len(usb['in'])
                return 1 if usb.get('n') else 0
            if o == 0x16: return usb.get('n', 0)
            if o == 0x24:
                if not usb['in']: trouble.append('read from an empty packet'); return 0
                b, usb['in'] = usb['in'][0], usb['in'][1:]; return b
            return 0
        return regs.get(a, 0)
    def write(u, off, n, v, _):
        a = 0xA0000000 + off; regs[a] = v
        if CARD(a): slot.write(a, v, n); return
        if a >> 12 == 0xA0900:
            o = a & 0xFFF
            if o == 0x24: usb['out'].append(v & 255)
            if o == 0x11 and v & 1:
                if len(usb['out']) > 64: trouble.append('packet too long')
                os.write(master, bytes(usb['out'])); usb['out'] = bytearray(); usb['tx'] = 2
            if o == 0x14 and not v:
                if usb['in'] and usb.get('n'): trouble.append('packet thrown away')
                usb['in'], usb['n'] = b'', 0
        if a == 0xA003001C and v == 0x1209: u.emu_stop()
    uc.mmio_map(0xA0000000, 0x1000000, read, None, write, None)
    signal.signal(signal.SIGTERM, lambda *_: uc.emu_stop()); print(os.ttyname(slave), flush=True)
    uc.reg_write(UC_ARM_REG_R0, U); uc.reg_write(UC_ARM_REG_SP, 0x70007F00)
    try: uc.emu_start(0x20000, 0, timeout=int(float(os.environ.get('FAKE_SECONDS', '100')) * 1e6))
    except UcError as e: print('CRASH', e, hex(uc.reg_read(UC_ARM_REG_PC)), hex(uc.reg_read(UC_ARM_REG_LR)), flush=True)
    finally: card.img.flush()
    print('written', card.count, 'blocks. Faults seen by the models:', slot.faults[:5] + trouble[:5] or 'none', flush=True)


if __name__ == '__main__': main()
