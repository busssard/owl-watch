# SPDX-License-Identifier: GPL-3.0-or-later
"""The watch on the PC: fixed memory of the chip, both bootloaders and the original software run one after the other, with made up
registers, a made up flash chip and the interrupt of the kernel timer. Nothing here touches a real watch.

It needs two files that are not part of this project: the owner's own backup (or an image made from it with patch.py) and the fixed memory
of the chip, brom.bin of https://github.com/BlueTheBoss/re-mt6261. Both are only read.

Not simulated here: radio, camera, USB (the storage chip is chip.py, the way out of the sound speaker.py), screen (what is sent to it is noted), time of single instructions, the cache."""
import calendar, collections, ctypes, importlib.util, os, struct, sys, threading, time
from pathlib import Path
import unicorn
from unicorn import arm_const as arm

HERE = Path(__file__).resolve().parent
R = [arm.UC_ARM_REG_R0 + i for i in range(13)]
SP, LR, PC, CPSR, SPSR = arm.UC_ARM_REG_SP, arm.UC_ARM_REG_LR, arm.UC_ARM_REG_PC, arm.UC_ARM_REG_CPSR, arm.UC_ARM_REG_SPSR
MAIN = 0x1000A5B0                       # first instruction of the main program
TICK_US = 4615                          # the kernel counts in frames of the phone network, 4.615 ms
PACKED = 0x22A000                       # from here the processor sees the unpacked code


def load_patch():
    spec = importlib.util.spec_from_file_location('stock_patch', HERE.parent / 'patch.py')
    m = importlib.util.module_from_spec(spec); sys.modules['stock_patch'] = m; spec.loader.exec_module(m)
    return m


def unpacked(flash):
    """the packed code of this image, as the chip shows it"""
    p = load_patch(); k = p.Packed(flash, p.Layout())
    return b''.join(k.unpack(i) for i in range(k.count))


class Stuck(Exception):
    pass


class Restart(Exception):
    """the watchdog of the chip would have restarted the watch now"""


class Machine:
    def __init__(s, flash, brom, say=lambda *a: None, restarted=False, ram=None):
        """restarted: the watchdog was the reason of this start. ram: what the memory still holds from before"""
        s.say, s.uc = say, unicorn.Uc(unicorn.UC_ARCH_ARM, unicorn.UC_MODE_ARM)
        uc = s.uc; uc.ctl_set_cpu_model(arm.UC_CPU_ARM_946)
        s.image = bytes(flash); s.code = unpacked(s.image); s.packed_on = False
        s.flash = ctypes.create_string_buffer(s.image, len(flash))                                      # 0x90000000: always as it is stored
        s.window = ctypes.create_string_buffer(s.image.ljust(0x800000, b'\xFF'), 0x800000)              # 0x10000000: with the unpacked code on top
        s.ram, s.fast = ctypes.create_string_buffer(0x400000), ctypes.create_string_buffer(0x20000)
        ro, rw = unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC, unicorn.UC_PROT_ALL
        uc.mem_map_ptr(0x10000000, 0x800000, ro, ctypes.addressof(s.window)); uc.mem_map_ptr(0x90000000, len(flash), ro, ctypes.addressof(s.flash))
        for a in (0, 0xF0000000): uc.mem_map_ptr(a, 0x400000, rw, ctypes.addressof(s.ram))              # the same memory twice, as in the chip
        uc.mem_map_ptr(0x70000000, 0x20000, rw, ctypes.addressof(s.fast))
        uc.mem_map(0xFFF00000, 0x10000); uc.mem_write(0xFFF00000, brom)
        s.regs, s.reads, s.writes, s.touched = {}, {}, {}, collections.Counter()
        uc.mmio_map(0xA0000000, 0x1000000, lambda *a: s._read(*a), 0xA0000000, lambda *a: s._write(*a), 0xA0000000); uc.mmio_map(0x82000000, 0x2000000, lambda *a: s._read(*a), 0x82000000, lambda *a: s._write(*a), 0x82000000)
        uc.hook_add(unicorn.UC_HOOK_MEM_READ_UNMAPPED | unicorn.UC_HOOK_MEM_WRITE_UNMAPPED | unicorn.UC_HOOK_MEM_FETCH_UNMAPPED | unicorn.UC_HOOK_MEM_WRITE_PROT, s._bad)
        s.slice = float(os.environ.get('OWL_SLICE', 3)) # ms of the PC that a tick may take. On a busy PC more, or the software gets too little done in a tick
        s.us, s.ticks, s.idle, s.nap, s.irq, s.patient = 0, 0, False, False, 0x100, True
        s.last, s.same, s.freed, s.faults, s.flash_log = None, 0, {}, [], []
        s.exceptions, s.exception, s.late = False, None, None
        s.pending = collections.deque(); s.restarted = restarted; s.kick = 0
        if ram: ctypes.memmove(s.ram, ram, len(ram))
        s._registers(); s._flash_chip(); s._screen()

    # ---------- registers ----------
    def _read(s, uc, off, n, base):
        a = base + off; f = s.reads.get(a)
        v = s.regs.get(a & ~3, 0) >> 8 * (a & 3) if f is None else f(n) if callable(f) else f
        if f is None and not s.patient:
            v = s._break(a, v)
        return v & (1 << 8 * n) - 1

    def _write(s, uc, off, n, v, base):
        a = base + off; f = s.writes.get(a)
        if f and f(n, v): return
        m = (1 << 8 * n) - 1 << 8 * (a & 3)
        s.regs[a & ~3] = s.regs.get(a & ~3, 0) & ~m | v << 8 * (a & 3) & m

    def _break(s, a, v):
        """a loop that waits for a register that nobody simulates gets other values after a while"""
        k = a, s.pc
        s.same = s.same + 1 if k == s.last else 0; s.last = k
        if s.same < 200: return v
        w = (0xFFFFFFFF, 0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400, 0x800, 0x1000, 0x2000, 0x4000, 0x8000, 0x80000000, 0x5555, 3, 7, 15)[(s.same - 200) // 4 % 23]
        s.freed[k] = w
        return w

    def _registers(s):
        r, g = s.reads, s.regs.get; s.hurry = 250000                                 # the bootloaders wait for seconds, so each look at the clock takes 1/8 s
        def micro(n): s.us += 1; return s.us // 2 + s.ticks * TICK_US & 0xFFFFFFFF
        def slow(n): s.us += s.hurry; return (s.us // 2 + s.ticks * TICK_US) * 32768 // 1000000 & 0xFFFFFFFF
        r[0xA0180088] = micro                                                       # microseconds
        r[0xA0180104] = r[0xA00C002C] = slow                                        # 32768 per second
        r[0xA00601A0] = lambda n: (s.irq, setattr(s, 'irq', 0x100))[0]              # number of the interrupt, 0x100 none
        r[0xA01F0040], r[0xA01F0008] = 4, 2                                         # kernel timer: it was the frame, last command done
        r[0xA0520034] = lambda n: g(0xA0520034, 0) | (0x80000000 if g(0xA0520034, 0) & 1 else 0)
        r[0xA0140008] = lambda n: g(0xA0140008, 0) | 0x100
        r[0xA0000008], r[0xA0000000], r[0xA01C0020] = 0x6261, 0xCB01, 4
        r[0xA0730048] = lambda n: 0 if s.button else 1                              # the round button
        s.button = True                                                             # somebody switches the watch on
        r[0xA0700A00] = lambda n: 0x20 if s.cable else 0
        s.cable = False
        # fixed memory
        r[0xA0170100], r[0xA0080014], r[0xA0110000], r[0xA01100C0], r[0xA01C0000], r[0xA0050160] = 0x1800, 0x60, 2, 0x8000, 0x8001, 0xFFFFFFFF
        r[0xA01800A0], r[0xA01800A8], r[0xA01800AC], r[0xA0050318] = 0x10, 0, 60, 2
        r[0xA0050090] = lambda n: 0x80 if g(0xA0050090) == 0x300F0000 else 0
        r[0x83010040] = 1; s.q = 0
        for a in range(0xA0790010, 0xA0790040, 4): r[a] = 730                       # battery and the other voltages: 4.0 V. With 0 V the original shows "battery low" and switches off after a minute
        r[0x82207CF4] = 0x8888                                                      # the signal processor of the radio says that it has started
        def quarter(n): s.q = (s.q + (2 if s.q == 0xFF9 else 1)) % 5000; return s.q     # never 0xFFA: the original stops at this value (0x1000B416)
        r[0x83020000] = quarter
        def packed(n, v):
            if v & 1 and not s.packed_on:
                s.packed_on = True; ctypes.memmove(ctypes.addressof(s.window) + PACKED, s.code, len(s.code))
        s.writes[0xA0520034] = packed
        s.epoch = calendar.timegm((2026, 12, 25, 10, 8, 0))                         # the clock chip
        def part(a, i, less=0):                                                     # until the kernel runs it reads back what was written there
            return lambda n: time.gmtime(s.epoch + s.ticks * TICK_US // 1000000)[i] - less if s.ticks else s.regs.get(a, 0)
        for a, i in ((0x14, 5), (0x18, 4), (0x1C, 3), (0x20, 2), (0x28, 1)): r[0xA0710000 + a] = part(0xA0710000 + a, i)
        r[0xA071002C] = part(0xA071002C, 0, 2000)
        r[0xA003000C] = 0x8000 if s.restarted else 0                                # watchdog: reason of the last restart
        s.writes[0xA0030008] = lambda n, v: setattr(s, 'kick', s.ticks)             # the original says that it is alive
        def restart(n, v):
            if v & 0xFFFF == 0x1209: s.gone = f'restarted by software from {s.pc:#x}. {s.exception or ""} {s.faults[:2]}'; s.uc.emu_stop()
        s.writes[0xA003001C] = restart; s.gone = None
        s.stale = s.again = False
        def cache(n, v):                                                            # new code was copied into memory: forget what was translated
            if v != 0x13 or s.again or s.patient: s.again = False; return False
            s.again = s.stale = True; s.uc.emu_stop(); return False                 # the write is done once more after going on, that does no harm
        s.writes[0xA0530004] = cache

    # ---------- the flash chip behind its controller ----------
    def _store(s, at, data):
        ctypes.memmove(ctypes.addressof(s.flash) + at, data, len(data))
        if not s.packed_on or at + len(data) <= PACKED: ctypes.memmove(ctypes.addressof(s.window) + at, data, len(data))

    def _flash_chip(s):
        box, st = bytearray(256), {'mac': 0, 'open': 0}
        for k in range(160): s.reads[0xA0140800 + k] = lambda n, k=k: int.from_bytes(box[k:k + n], 'little')
        for k in range(256): s.writes[0xA0140800 + k] = lambda n, v, k=k: (box.__setitem__(slice(k, k + n), v.to_bytes(n, 'little')), True)[1]
        s.reads[0xA0140000] = lambda n: st['mac']
        s.reads[0xA0140044] = lambda n: s.regs.get(0xA0140044, 0) | (0x2000 if s.regs.get(0xA0140044, 0) >> 9 & 1 else 0)

        def go(n, v):
            if not v & 4: st['mac'] = v & ~3; return True
            out, back = s.regs.get(0xA0140010, 0), s.regs.get(0xA0140014, 0); c, at, ans = box[0], int.from_bytes(box[1:4], 'big'), b''
            if c in (0x9F, 0xAF): ans = bytes.fromhex('ef4016')
            elif c == 5: ans = bytes([st['open'] << 1]) * back
            elif c in (6, 4): st['open'] = int(c == 6)
            elif c in (0x20, 0x52, 0xD8) and out >= 4:
                k = {0x20: 0x1000, 0x52: 0x8000, 0xD8: 0x10000}[c]; at &= ~(k - 1); s._store(at, b'\xFF' * k); s.flash_log.append(('erase', at, k, s.lr)); st['open'] = 0
            elif c in (2, 0x32, 0x38) and out >= 4:
                d = bytes(box[4:out]); s._store(at, bytes(x & y for x, y in zip(s.flash.raw[at:at + len(d)], d))); s.flash_log.append(('write', at, len(d), s.lr)); st['open'] = 0
            elif c in (3, 0x0B, 0xEB): ans = s.flash.raw[at:at + back]
            box[out:out + back] = ans.ljust(back, b'\0')[:back]
            st['mac'] = (v | 2) & ~1; return True
        s.writes[0xA0140000] = go

    # ---------- the screen engine ----------
    def _screen(s):
        """at the start bit: up to four layers, the part of the picture and the list of commands for the panel are read, the glass gets the picture"""
        s.glass, s.sent, s.other, s.on_picture = bytearray(240 * 284 * 2), [], [], None
        def go(n, v):
            if not v & 0x8000: return False
            s.pending.append(28)                                                    # done: the interrupt of the engine
            g = lambda a: s.regs.get(0xA0450000 + a, 0)
            words, box, last = [g(0xC00 + 4 * i) for i in range(40)], {}, None
            for w in words:                                                         # 2A columns, 2B rows, 2C pixels follow
                if w & 0x800000: last = w & 0xFF; box[last] = []
                elif last is not None: box[last].append(w & 0xFF)
                if last == 0x2C: break
            if 0x2C not in box or len(box.get(0x2A, ())) < 4 or len(box.get(0x2B, ())) < 4:
                s.other.append((s.ticks, hex(g(0x80)), [hex(x) for x in words[:14]])); return False    # not to the panel
            (x0, x1), (y0, y1) = ((c[0] << 8 | c[1], c[2] << 8 | c[3]) for c in (box[0x2A][:4], box[0x2B][:4]))
            w, h, roi = g(0x90) & 0xFFFF, g(0x90) >> 16, g(0x84); layers = []
            for i in range(4):
                b = 0xB0 + 0x30 * i
                if g(0x80) >> 31 - i & 1: layers.append((g(b + 0xC), g(b + 0x1C) & 0xFFFF, (roi & 0xFFFF) - (g(b + 8) & 0xFFFF), (roi >> 16) - (g(b + 8) >> 16), g(b + 0x10) & 0xFFFF, g(b + 0x10) >> 16))
            assert (x1 - x0 + 1, y1 - y0 + 1) == (w, h), 'window and picture differ'
            for mem, pitch, dx, dy, lw, lh in layers:
                for y in range(h):
                    if not 0 <= y + dy < lh or not 0 <= y0 + y < 284: continue
                    n_ = min(w, lw - dx, 240 - x0)
                    if n_ > 0: s.glass[((y0 + y) * 240 + x0) * 2:((y0 + y) * 240 + x0 + n_) * 2] = s.rd(mem + (y + dy) * pitch + dx * 2, n_ * 2)
            s.sent.append((s.ticks, x0, y0, x1, y1, [hex(m[0]) for m in layers]))
            if s.on_picture: s.on_picture()
            return False
        s.writes[0xA045000C] = go; s.reads[0xA0450008] = 1                          # interrupt because the picture is out

        def bus(n, v):                                                              # I2C: every talk ends at once, all chips answer 0
            if v & 1: s.pending.append(36)
            return False
        s.writes[0xA0120024] = bus; s.reads[0xA012000C] = 1

        def draw(n, v):                                                             # the drawing engine: only its "done", it paints nothing here
            if v & 1: s.pending.append(33)
            return False
        s.writes[0xA0440000] = draw

    def png(s, path):
        """the glass as a picture file"""
        import zlib
        rows = b''
        for y in range(284):
            r = struct.unpack_from('<240H', s.glass, y * 480)
            rows += b'\0' + b''.join(bytes(((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31)) for c in r)
        part = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
        Path(path).write_bytes(b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>2I5B', 240, 284, 8, 2, 0, 0, 0)) + part(b'IDAT', zlib.compress(rows)) + part(b'IEND', b''))

    # ---------- small helpers ----------
    pc = property(lambda s: s.uc.reg_read(PC)); lr = property(lambda s: s.uc.reg_read(LR)); sp = property(lambda s: s.uc.reg_read(SP))
    def arg(s, i): return s.uc.reg_read(R[i]) if i < 4 else s.r32(s.sp + 4 * (i - 4))
    def rd(s, a, n): return bytes(s.uc.mem_read(a, n))
    def r32(s, a): return struct.unpack('<I', s.uc.mem_read(a, 4))[0]
    def r16(s, a): return struct.unpack('<H', s.uc.mem_read(a, 2))[0]
    def r8(s, a): return s.uc.mem_read(a, 1)[0]
    def w32(s, a, v): s.uc.mem_write(a, struct.pack('<I', v & 0xFFFFFFFF))
    def text(s, a, n=100): return s.rd(a, n).split(b'\0')[0].decode('latin-1')
    def at(s, a, f):
        h = s.uc.hook_add(unicorn.UC_HOOK_CODE, lambda uc, ad, n, _: f(), begin=a & ~1, end=(a & ~1) + 1)
        s.uc.ctl_flush_tb(); return h                                               # code that has run already does not know the new hook
    def stub(s, a, f):
        """replaces a function: f(machine) gives its result"""
        def h():
            v = f(s) if callable(f) else f
            if v is not None: s.uc.reg_write(R[0], v & 0xFFFFFFFF)
            s.uc.reg_write(PC, s.lr)
        return s.at(a, h)
    def _bad(s, uc, kind, a, n, v, _):
        if s.exceptions: return False
        s.faults.append((kind, a, s.pc, s.lr, s.sp)); s.say(f'fault: access {kind} to {a:#x} at {s.pc:#x}, called from {s.lr:#x}')
        return False

    # ---------- running ----------
    def _helper(s):
        """unicorn sometimes loses the end of a very short time slice and then never comes back out of an endless loop. So somebody else looks too"""
        while True:
            time.sleep(0.02); t = s.late
            if t and time.time() > t: s.uc.emu_stop()

    def _go(s, ms, until=0xFFFFFFF0):
        if s.late is None: s.late = 0; threading.Thread(target=s._helper, daemon=True).start()
        s.late = time.time() + ms / 1000 + 0.05
        try: s._run(ms, until)
        finally: s.late = 0

    def _run(s, ms, until):
        try: s.uc.emu_start(s.pc | s.uc.reg_read(CPSR) >> 5 & 1, until, timeout=int(ms * 1000))
        except unicorn.UcError as e:
            if s.exceptions and not s.uc.reg_read(CPSR) & 0x80:                     # as the processor does it: into the handler of the original
                c, pc = s.uc.reg_read(CPSR), s.pc & ~1; kind = 0x1B if 'INSN' in str(e.errno) or e.errno == unicorn.UC_ERR_INSN_INVALID or e.errno == unicorn.UC_ERR_EXCEPTION else 0x17
                s.exception = f'{e} at {pc:#x}'; s.uc.reg_write(CPSR, c & ~0x3F | 0x80 | kind); s.uc.reg_write(SPSR, c)
                s.uc.reg_write(LR, pc + (2 if kind == 0x1B else 8)); s.uc.reg_write(PC, 4 if kind == 0x1B else 0x10); return
            s.faults.append((str(e), s.pc, s.lr, s.sp)); raise Stuck(f'{e} at {s.pc:#x}, called from {s.lr:#x}')
        if s.gone: raise Restart(s.gone)
        if s.stale: s.stale = False; s.uc.ctl_flush_tb()

    def boot(s, secs=60):
        """fixed memory, both bootloaders, then the main program until its idle task"""
        uc = s.uc; early = ctypes.create_string_buffer(s.image, len(s.image)); s.early = early
        uc.mem_unmap(0, 0x400000); uc.mem_map_ptr(0, 0x400000, unicorn.UC_PROT_ALL, ctypes.addressof(early))          # at first the flash lies at 0
        s.at(0xFFF07396, lambda: uc.reg_write(PC, 0xFFF0739B))
        first = 0x70006140; stop = s.at(first, uc.emu_stop); uc.reg_write(CPSR, 0xD3); uc.reg_write(PC, 0xFFF00000)
        uc.emu_start(0xFFF00000, 0, timeout=secs * 1000000)
        if s.pc & ~1 != first: raise Stuck(f'the fixed memory did not start the first bootloader, pc {s.pc:#x}')
        uc.hook_del(stop); uc.mem_unmap(0, 0x400000); uc.mem_map_ptr(0, 0x400000, unicorn.UC_PROT_ALL, ctypes.addressof(s.ram))
        stop = s.at(MAIN, uc.emu_stop); s._go(secs * 1000); uc.hook_del(stop)
        if s.pc & ~1 != MAIN: raise Stuck(f'the bootloaders did not start the main program, pc {s.pc:#x}')
        s.say('bootloaders done'); s.patient, s.hurry = False, 20                       # the original reads this clock until it gets the same number twice
        def nap(): s.nap = True
        def awake():
            if s.nap: s.nap = False; s.idle = True; uc.emu_stop()
        s.at(0x70008A8C, nap); s.at(0x70008A72, awake)                              # the loop of the idle task
        def around():
            if not s.patient_idle and not uc.reg_read(CPSR) & 0x80: s.idle = True; uc.emu_stop()
        s.patient_idle = True
        s.at(0x700082C8, around)                                                    # its outer loop, used while it must not sleep
        for a, t in ((0x10075B18, 'packed code'), (0x10090FB8, 'fatal error'), (0x10067D00, 'assert')):
            s.at(a, lambda t=t: s.faults.append((t, s.arg(0), s.pc, s.lr, s.sp)))
        end = time.time() + secs
        while not s.idle:
            s._go(200)
            if time.time() > end: raise Stuck(f'no idle task after {secs} seconds, pc {s.pc:#x}')
        s.patient_idle = False; s.say('idle task reached')

    def interrupt(s, number):
        c = s.uc.reg_read(CPSR)
        if c & 0x80: return False
        pc = s.pc & ~1; s.irq = number
        s.uc.reg_write(CPSR, c & ~0x3F | 0x92); s.uc.reg_write(SPSR, c); s.uc.reg_write(LR, pc + 4); s.uc.reg_write(PC, 0x18)
        return True

    def tick(s, n=1):
        """n ticks of the kernel, 4.615 ms each. The idle task skips the rest of its tick"""
        for _ in range(n):
            s.ticks += 1; s.pending.appendleft(11); s.idle = False
            if s.ticks - s.kick > 890: raise Restart(f'no sign of life for 4.1 s, pc {s.pc:#x}')
            while s.pending:
                tries = 0
                while not s.interrupt(s.pending[0]):
                    s._go(s.slice / 10); tries += 1
                    if tries > (3000 if s.exception else 20000): raise Restart(f'interrupts stay off at {s.pc:#x}, nobody answers the watchdog. {s.exception or ""}')
                s.pending.popleft(); s.idle = False; s._go(s.slice)
                if s.faults: raise Stuck(f'fault {s.faults[-1]}')

    def tasks(s):
        out, m, p = {}, s.ram.raw, -1
        while (p := m.find(b'KSAT', p + 1)) >= 0: out[m[p + 4:p + 12].split(b'\0')[0].decode('latin-1')] = struct.unpack_from('<I', m, p + 16)[0]
        return out


def arguments(doc, extra=()):
    """the same words for all scripts: IMAGE --brom FILE [--out FOLDER]"""
    import argparse
    p = argparse.ArgumentParser(description=doc, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('image', nargs='+', type=Path, help='backup or changed image'); p.add_argument('--brom', type=Path, required=True, help='fixed memory of the chip, brom.bin of re-mt6261')
    p.add_argument('--out', type=Path, default=Path('.'), help='folder for pictures and logs, outside of the project')
    for a, k in extra: p.add_argument(a, **k)
    a = p.parse_args(); a.out.mkdir(parents=True, exist_ok=True); return a
