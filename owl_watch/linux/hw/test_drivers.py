#!/usr/bin/env python3
"""Runs the compiled sd.c and rtc.c on a simulated MT6261: memory card block with a card behind it, and the clock.
Needs gcc-arm-none-eabi and the python package unicorn. The models are strict: a wrong order counts as a fault."""
import os, struct, subprocess, sys, tempfile
from unicorn import Uc, UcError, UC_ARCH_ARM, UC_MODE_THUMB
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_SP

HERE = os.path.dirname(os.path.abspath(__file__))
FLAGS = '-std=c99 -march=armv5te -mthumb -mthumb-interwork -Os -Wall -ffreestanding -fno-strict-aliasing -nostdlib -nostartfiles'.split()
MSDC, RTC, BUF = 0xA0130000, 0xA0710000, 0x200000
E = dict(OK=0, STUCK=1, NOCARD=2, KIND=3, BUSY=4, SILENT=5, CMDCRC=6, STATUS=7, DATATIME=8, DATACRC=9, RANGE=10, DENIED=11, LOCKED=12, VERIFY=13, LAYOUT=14, FULL=15, CLOSED=16)

def build():
    with tempfile.TemporaryDirectory() as d:
        elf, img = d + '/t.elf', d + '/t.bin'
        subprocess.run(['arm-none-eabi-gcc', *FLAGS, '-Wl,-Ttext=0x20000,-e,sd_open', *(f'{HERE}/{f}.c' for f in ('sd', 'rtc', 'a23')), '-lgcc', '-o', elf], check=True)
        subprocess.run(['arm-none-eabi-objcopy', '-O', 'binary', elf, img], check=True)
        nm = subprocess.run(['arm-none-eabi-nm', elf], check=True, capture_output=True, text=True).stdout
        return open(img, 'rb').read(), {l.split()[2]: int(l.split()[0], 16) for l in nm.splitlines() if len(l.split()) == 3}

def csd(blocks, v2=False, protect=0):
    v = 1 << 0 | protect << 12
    if v2: v |= 1 << 126 | 9 << 80 | (blocks // 1024 - 1) << 48
    else:
        k = 10 if blocks > 0x200000 // 2 - 1 else 9                    # 2 ** k bytes in a unit
        v |= k << 80 | (blocks >> (k - 9) + 9) - 1 << 62 | 7 << 47
    return v

class Card:
    """A card with the states of the SD specification. Every block that is written is logged."""
    def __init__(s, blocks=0x100000, big=False, v2=True, protect=0, mmc=False, **fault):
        s.blocks, s.big, s.v2, s.mmc, s.data, s.written, s.log = blocks, big, v2, mmc, {}, [], []
        s.csd, s.cid, s.fault = csd(blocks, big, protect), 0x9D << 120 | 0x1234567 << 8 | 1, fault
        s.state, s.app, s.polls, s.err = 0, False, 0, 0
    def r1(s, extra=0): v = s.state << 9 | (0x100 if s.state == 4 else 0) | (0x20 if s.app else 0) | s.err | extra; s.err = 0; return v
    def bad(s): s.err |= 1 << 22; return None
    def command(s, n, arg):
        """returns the kind of answer and its value, None: no answer"""
        s.log.append(n); app, s.app = s.app, False
        if n == 0: s.state, s.polls, s.err = 0, 0, 0; return 0, 0
        if s.mmc: return (3, 0x80FF8000) if n == 1 else None
        if s.fault.get('dead'): return None
        if n == 8: return (1, s.fault.get('echo', arg & 0xFFF)) if s.v2 and s.state == 0 else s.bad()
        if n == 55: s.app = True; return 1, s.r1()
        if n == 41 and app and s.state == 0:
            if arg: s.polls += 1
            up = s.polls > s.fault.get('polls', 3); s.state = 1 if up else 0
            return 3, s.fault.get('window', 0xFF8000) | up << 31 | (up and s.big and arg >> 30 & 1) << 30
        if n == 2 and s.state == 1: s.state = 2; return 2, s.cid
        if n == 3 and s.state in (2, 3): s.state = 3; return 6, 0xB368 << 16 | 3 << 9 | 0x100
        if n == 9 and s.state == 3 and arg == 0xB3680000: return 2, s.csd
        if n == 7 and s.state == 3 and arg == 0xB3680000: a = s.r1(); s.state = 4; return 7, a
        if n == 13 and s.state >= 3 and arg == 0xB3680000: return 1, s.r1()
        if n == 12 and s.state in (5, 6): a = s.r1(); s.state = 4; return 7, a
        if n == 16 and s.state == 4 and arg == 512: return 1, s.r1()
        if n in (17, 24) and s.state == 4:
            s.at = arg if s.big else arg >> 9
            if (not s.big and arg & 511) or s.at >= s.blocks: return 1, s.r1(1 << 30)
            a = s.r1(); s.state = 5 if n == 17 else 6; return 1, a
        return s.bad()

class Watch:
    code, sym = build()
    def __init__(s, card=None):
        s.card, s.now, s.frozen, s.faults, s.reg = card, 0, False, [], {}
        s.fifo, s.todo, s.cmdsta, s.datsta, s.busy, s.resp, s.into = [], [], 0, 0, 0, 0, None
        s.hush = False                                                    # the controller itself is dead
        s.rtc_open()
        s.u = Uc(UC_ARCH_ARM, UC_MODE_THUMB); s.u.mem_map(0, 0x400000); s.u.mem_write(0x20000, s.code)
        s.u.mmio_map(0xA0000000, 0x1000000, s.rd, None, s.wr, None); s.trouble = None
    def call(s, f, *a):
        for r, v in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2), a): s.u.reg_write(r, v)
        s.u.reg_write(UC_ARM_REG_SP, 0x3F0000); s.u.reg_write(UC_ARM_REG_LR, 0x1001)
        s.u.emu_start(s.sym[f] | 1, 0x1000)
        if s.trouble: raise s.trouble
        return s.u.reg_read(UC_ARM_REG_R0)
    def word(s, a): return struct.unpack('<I', s.u.mem_read(a, 4))[0]
    def sd(s, i): return s.word(s.sym['sd'] + 4 * i)                       # 0 blocks, 1 first, 2 count
    def rd(s, u, off, n, _):
        try: return s.read(0xA0000000 + off)
        except Exception as x: s.trouble = x; u.emu_stop(); return 0
    def wr(s, u, off, n, v, _):
        try: s.write(0xA0000000 + off, v, n)
        except Exception as x: s.trouble = x; u.emu_stop()

    def read(s, a):
        if a == 0xA0180104: s.now += not s.frozen; return s.now & 0xFFFFFFFF
        if MSDC <= a < MSDC + 0x100: return s.msdc_read(a - MSDC)
        if RTC <= a < RTC + 0x100: return s.rtc_read(a - RTC)
        if a == 0xA07001C0: return s.reg.get(a, 0x42) | (s.reg.get(a, 0) & 1) << 15
        return s.reg.get(a, 0)
    def write(s, a, v, n):
        if a == 0xA0010324: s.reg['gate'] = s.reg.get('gate', 0) | v
        elif a == 0xA0010314: s.reg['gate'] = s.reg.get('gate', 0) & ~v
        elif MSDC <= a < MSDC + 0x100: assert n == 4; s.msdc_write(a - MSDC, v)
        elif RTC <= a < RTC + 0x100: assert n == 2; s.rtc_write(a - RTC, v)
        else:
            if a == 0xA07001C0 and (v ^ s.reg.get(a, 0x42)) & 0x7FFE: s.faults.append('voltage of the card changed')
            s.reg[a] = v

    # ---------- memory card block
    def msdc_read(s, o):
        if s.into is not None and s.fifo and s.now % 3: s.into.append(s.fifo.pop(0)); s.arrived()      # the card takes the data
        if o == 4:
            while s.todo and len(s.fifo) < 8: s.fifo.append(s.todo.pop(0)); s.datsta |= (not s.todo) * (4 if s.crc else 1)
            return len(s.fifo) << 4 | (len(s.fifo) == 8) | (not s.fifo) << 1 | bool(s.fifo) << 2
        if o == 0x10:
            if not s.fifo: s.faults.append('read from an empty FIFO')
            return s.fifo.pop(0) if s.fifo else 0
        if o == 0x2C: s.work(); return 0x8000 | (0x11 if s.now < s.busy else 0)
        if 0x30 <= o < 0x40: return s.resp >> (o - 0x30) * 8 & 0xFFFFFFFF
        if o == 0x40: v, s.cmdsta = s.cmdsta, 0; return v
        if o == 0x44: v, s.datsta = s.datsta, 0; return v
        return s.reg.get(MSDC + o, 0x8000 if o == 0x20 else 0)
    def msdc_write(s, o, v):
        if o == 4: s.fifo = [] if v >> 14 & 1 else s.fifo
        elif o == 0x10:
            if len(s.fifo) >= 8: s.faults.append('wrote into a full FIFO')
            if s.into is None: s.faults.append('data without a write command')
            s.fifo.append(v)
        elif o == 0x24: s.send(v)
        else:
            if o == 0 and v & 2: s.fifo, s.todo, s.into = [], [], None
            s.reg[MSDC + o] = v
    def work(s):
        if s.card and s.card.state == 7 and s.now >= s.busy: s.card.state = 4
    def send(s, w):
        r = lambda o: s.reg.get(MSDC + o, 0)
        cfg, n, c = r(0), w & 63, s.card; s.work()
        if s.hush or not (s.reg.get('gate', 0) & 8 and cfg & 1 and not cfg & 2 and r(0x20) >> 16 & 1): return      # no clock: nothing happens
        if s.now < s.busy: s.faults.append('command while busy')
        div = cfg >> 8 & 255; khz = 94500 / 4 / (div or .5); s.cmdsta = 2
        pins = all(s.reg.get(0xA0020C00 + (p >> 3) * 16, 0) >> (p & 7) * 4 & 15 == 1 for p in range(31, 37))
        if n == 0: s.cmdsta = 1
        if not c or not pins or not s.reg.get(0xA07001C0, 0) & 1: return
        if c.state < 3 and khz > 400: s.faults.append(f'command {n} too fast: {khz:.0f} kHz')
        a = c.command(n, s.reg.get(MSDC + 0x28, 0))
        if a is None or n == 0: return
        if n in c.fault.get('crc_cmd', ()): s.cmdsta = 4; return
        kind, s.resp = a
        if w >> 7 & 7 != kind: s.faults.append(f'command {n} with answer kind {w >> 7 & 7}, expected {kind}')
        s.cmdsta = 1
        if n == 17 and c.state == 5:
            if w >> 11 & 7 != 1 or r(0x20) & 0xFFF != 512: s.faults.append('wrong data setting')
            f = c.fault; s.crc = f.get('crc_read', 0) > 0; f['crc_read'] = f.get('crc_read', 0) - 1; c.state = 4; s.datsta = 0
            if f.get('no_data'): s.datsta = 2 if f['no_data'] == 1 else 0; return
            s.todo = list(struct.unpack('<128I', c.data.get(c.at, bytes(512))))
        if n == 24 and c.state == 6:
            if w >> 11 & 7 != 5: s.faults.append('wrong data setting')
            s.into, s.datsta = [], 0
    def arrived(s):
        if len(s.into) < 128: return
        c, d, s.into = s.card, struct.pack('<128I', *s.into), None
        if c.fault.get('crc_write', 0) > 0: c.fault['crc_write'] -= 1; c.state = 4; s.datsta |= 4; return
        s.datsta |= 1; c.state = 7; s.busy = s.now + c.fault.get('busy', 200)
        if c.fault.get('protected'): c.err |= 1 << 26; return
        c.written.append(c.at); c.data[c.at] = bytes([d[0] ^ 1]) + d[1:] if c.fault.get('forgets') else d

    # ---------- clock. Writes wait until the commit, a commit needs the unlock sequence once the two keys are right
    def rtc_open(s, sec=0, valid=True):
        s.r = {0: 0x0D, 0x50: 0xA357 if valid else 0, 0x54: 0x67D2 if valid else 7, 0x78: 0x1016 | (0 if valid else 0x8001)}; s.w = {}
        for k in range(12, 19): s.r[4 * k] = 0xAB00                        # other values of the old software live in the upper bits
        s.lock, s.base, s.sta, s.rb, s.stuck, s.off, s.slow = 0, sec - s.now // 32768, 0, 0, False, False, 0
    def fields(s):
        import datetime
        t = datetime.datetime(2000, 1, 1) + datetime.timedelta(seconds=s.base + s.now // 32768)
        return [t.second, t.minute, t.hour, t.day, t.isoweekday(), t.month, t.year - 2000]
    def rtc_read(s, o):
        s.now += not s.frozen
        if o == 0: return s.r[0] & 0x0F | (0x40 if s.stuck or s.now < s.rb else 0)
        if 0x14 <= o < 0x30: s.now += s.slow; return s.fields()[(o - 0x14) // 4]
        if o == 4:
            f, m = s.fields(), s.r.get(0x10, 0)
            if s.r.get(8, 0) & 1 and all(m >> i & 1 or s.r[0x30 + 4 * i] & 0x7F >> (i < 6) + (i in (2, 3)) == f[i] for i in range(7)): s.sta |= 1
            v, s.sta = s.sta, 0; return v
        return s.r.get(o, 0)
    def rtc_write(s, o, v):
        if s.stuck or s.now < s.rb: s.faults.append(f'clock register {o:#x} written while busy')
        if o != 0x74: s.w[o] = v; return
        s.rb = s.now + 5; w, s.w = s.w, {}
        keys = s.r[0x50] == 0xA357 and s.r[0x54] == 0x67D2
        if 0x68 in w: s.lock = {(0, 0x586A): 1, (1, 0x9136): 2}.get((s.lock if s.lock < 2 or w[0x68] != 0x586A else 0, w.pop(0x68)), 0)
        if not w: return
        if keys and s.lock != 2: s.faults.append('commit without unlocking'); return
        if 0 in w:
            v = w.pop(0)
            if v >> 8 == 0x43:
                if v & 0x10: s.r[0x50] = 0; s.faults.append('power keys erased')
                if s.r[0] & ~v & 0x0C: s.off = True; s.faults.append('THE WATCH SWITCHED ITSELF OFF')
                s.r[0] = v & 0x0F
        if any(0x14 <= k < 0x30 for k in w):
            import datetime
            f = [w[0x14 + 4 * i] for i in range(7)]; t = datetime.datetime(2000 + f[6], f[5], f[3], f[2], f[1], f[0])
            assert t.isoweekday() == f[4]; s.base = int((t - datetime.datetime(2000, 1, 1)).total_seconds()); s.base -= s.now // 32768
        if w.get(0x78, 0) & 8: s.r['reset'] = 1
        s.r.update(w)
        if 0x78 in w: s.r[0x78] = w[0x78] & 0x7FFE | (0 if s.r.get('reset') else 0x8001)

count = 0
def check(name, got, want=True):
    global count
    if got != want: sys.exit(f'WRONG  {name}: {got}, expected {want}')
    count += 1; print('ok    ', name)
def clean(name, w): check(name + ', no fault seen by the model', w.faults, [])

def table(card, *parts, sig=b'\x55\xAA'):
    b = bytearray(512); b[510:] = sig
    for i, (kind, at, n) in enumerate(parts): b[446 + 16 * i:462 + 16 * i] = struct.pack('<B3xB3xII', 0x80 if i == 0 else 0, kind, at, n)
    card.data[0] = bytes(b); return card
def volume(n): b = bytearray(512); b[:3] = b'\xEB\x3C\x90'; b[11:13] = b'\0\2'; b[13] = 8; b[16] = 2; b[32:36] = struct.pack('<I', n); b[510:] = b'\x55\xAA'; return bytes(b)
def pattern(k): return bytes((i * 7 + k) & 255 for i in range(512))
def opened(card, first=0, n=0, want='OK'):
    w = Watch(card); w.result = w.call('sd_open', first, n); check('open', w.result, E[want]); return w

def storage():
    big = dict(big=True, blocks=0x100000)
    for name, kw in (('512 MB, byte addresses', {}), ('512 MB, block addresses', big), ('old card without command 8', dict(v2=False, blocks=0x40000))):
        c = Card(**kw); c.data[0] = pattern(1); c.data[c.blocks - 1] = pattern(2); w = opened(c)
        check(name + ': size', w.sd(0), c.blocks)
        for lba, k in ((0, 1), (c.blocks - 1, 2)):
            check(name + f': read {lba}', w.call('sd_read', lba, BUF + 1), 0); check('content', bytes(w.u.mem_read(BUF + 1, 512)), pattern(k))
        check('behind the end', w.call('sd_read', c.blocks, BUF), E['RANGE'])
        check('read only: write refused', [w.call('sd_write', x, BUF) for x in (0, 5, c.blocks - 1)], [E['DENIED']] * 3)
        check('no write command was ever sent', 24 in c.log or 25 in c.log or c.written != [], False); clean(name, w)
    check('voltage and other bits kept', w.reg[0xA07001C0] & 0x7FFF, 0x43)

    check('closed', Watch(Card()).call('sd_read', 0, BUF), E['CLOSED'])
    check('no card', Watch(None).call('sd_open', 0, 0), E['NOCARD'])
    check('MMC instead of SD', Watch(Card(mmc=True)).call('sd_open', 0, 0), E['KIND'])
    check('wrong echo', Watch(Card(echo=0x155)).call('sd_open', 0, 0), E['KIND'])
    check('wrong voltage', Watch(Card(window=0)).call('sd_open', 0, 0), E['KIND'])
    w = Watch(Card(polls=10 ** 9)); check('never ready', w.call('sd_open', 0, 0), E['BUSY']); check('gave up after about 1.1 s', 1.0 < w.now / 32768 < 1.4)
    w = Watch(Card()); w.hush = True; check('controller dead', w.call('sd_open', 0, 0), E['STUCK']); check('gave up within 1 s', w.now / 32768 < 1)
    check('damaged answer', Watch(Card(crc_cmd=(55,))).call('sd_open', 0, 0), E['CMDCRC'])

    c = Card(); c.data[9] = pattern(9); w = opened(c)
    c.fault['crc_read'] = 2; check('two damaged reads, the third is good', w.call('sd_read', 9, BUF), 0); check('content', bytes(w.u.mem_read(BUF, 512)), pattern(9))
    c.fault['crc_read'] = 3; check('damaged data', w.call('sd_read', 9, BUF), E['DATACRC'])
    c.fault.update(crc_read=0, no_data=1); check('no data, seen by the controller', w.call('sd_read', 9, BUF), E['DATATIME'])
    t = w.now; c.fault['no_data'] = 2; check('no data, seen by our own clock', w.call('sd_read', 9, BUF), E['DATATIME']); check('three tries of 1.65 s', 4.9 < (w.now - t) / 32768 < 6)
    c.fault['no_data'] = 0; check('works again', w.call('sd_read', 9, BUF), 0)
    c.fault['dead'] = 1; check('card vanished', w.call('sd_read', 9, BUF), E['SILENT']); clean('errors', w)

    free = lambda c: (lambda w: (E['OK'] == w.call('sd_open', 0, 0) and w.call('sd_free', BUF, BUF + 4, BUF + 8), w.word(BUF), w.word(BUF + 4), w.word(BUF + 8), c.written, w.faults))(Watch(c))
    N = 0x100000
    check('free space behind two partitions', free(table(Card(), (6, 0x100, 0x80000), (0x0C, 0x80100, 0x70000))), (0, 0xF0100, N - 0xF0100, 1, [], []))
    c = table(Card(), (6, 0x100, 0x80000)); c.data[N - 1] = pattern(3); check('free space, but not blank', free(c), (0, 0x80100, N - 0x80100, 0, [], []))
    c = table(Card(), (6, 0x100, 0x80000)); c.data[0x100] = volume(0x90000); check('volume larger than its partition', free(c), (0, 0x90100, N - 0x90100, 1, [], []))
    c = Card(); c.data[0] = volume(0xFF000); check('no table, one volume from block 0', free(c), (0, 0xFF000, 0x1000, 1, [], []))
    for name, c, e in (('up to the end', table(Card(), (6, 0x100, N - 0x100)), 'FULL'), ('beyond the end', table(Card(), (6, 0x100, N)), 'FULL'), ('empty chip', Card(), 'LAYOUT'),
                       ('table without partitions', table(Card()), 'LAYOUT'), ('GPT', table(Card(), (0xEE, 1, 0x1000)), 'LAYOUT'), ('no signature', table(Card(), (6, 0x100, 0x1000), sig=b'\0\0'), 'LAYOUT')):
        check('no free space: ' + name, free(c), (E[e], 0, 0, 0, [], []))

    new = lambda **k: table(Card(**k), (6, 0x100, 0xF0000)); F = 0xF0100
    for name, a, n in (('inside the partition', 0x200, 1), ('one block too early', F - 1, 4), ('one block too long', F, N - F + 1), ('behind the end', N, 1), ('overflow', F, 0xFFFFFFFF)):
        w = opened(new(), a, n, 'DENIED'); check(f'range {name}: still no writing', (w.call('sd_write', F, BUF), w.card.written, w.call('sd_read', 0, BUF)), (E['DENIED'], [], 0))
    check('full chip: no writing', Watch(table(Card(), (6, 0x100, N - 0x100))).call('sd_open', N - 1, 1), E['FULL'])
    check('protected chip', Watch(new(protect=1)).call('sd_open', F, 1), E['LOCKED'])
    c = new(); w = opened(c, N - 8, 4); check('opening writes nothing', (c.written, 24 in c.log), ([], False)); w.u.mem_write(BUF + 3, pattern(5))
    check('write', w.call('sd_write', N - 5, BUF + 3), 0); check('content', c.data[N - 5], pattern(5))
    check('neighbours refused', [w.call('sd_write', x, BUF) for x in (N - 9, N - 4, 0, 0xFFFFFFFF)], [E['DENIED']] * 4); check('exactly one block written', c.written, [N - 5])
    c.fault['crc_write'] = 1; check('damaged on the way in', w.call('sd_write', N - 6, BUF), E['DATACRC']); check('and again', w.call('sd_write', N - 6, BUF), 0)
    c.fault['forgets'] = 1; check('chip stores something else', w.call('sd_write', N - 6, BUF), E['VERIFY']); c.fault['forgets'] = 0
    c.fault['protected'] = 1; check('chip refuses', w.call('sd_write', N - 6, BUF), E['LOCKED']); c.fault['protected'] = 0; clean('writing', w)
    c.fault['busy'] = 10 ** 9; check('busy for ever', w.call('sd_write', N - 6, BUF), E['BUSY']); w.call('sd_close'); check('closed again', w.call('sd_write', N - 6, BUF), E['CLOSED'])

def clock():
    import datetime
    sec = lambda *a: int((datetime.datetime(*a) - datetime.datetime(2000, 1, 1)).total_seconds())
    w = Watch(); get = lambda: (w.call('rtc_get', BUF), w.word(BUF))
    for t in [(2000, 1, 1), (2000, 2, 29, 23, 59, 59), (2000, 12, 31, 23, 59, 59), (2001, 1, 1), (2026, 12, 25, 12, 34, 56), (2028, 2, 29), (2028, 3, 1), (2099, 12, 31, 23, 59, 50)]:
        w.rtc_open(777); check(f'set and read {t}', (w.call('rtc_set', sec(*t)), get()), (0, (0, sec(*t))))
    for d in sorted({*range(0, 36525, 97), *(k + i for k in range(0, 36525, 1461) for i in (0, 59, 60, 365, 366, 1460))}):
        w.rtc_open(d * 86400 + 5); assert get() == (0, d * 86400 + 5), d
    check('dates from 2000 to 2099 read back', True); clean('setting', w)
    check('2100 refused', w.call('rtc_set', 36525 * 86400), 3)
    w.rtc_open(1000, valid=False); check('lost clock is reported', w.call('rtc_get', BUF), 2); check('and started again, power switch kept', (w.call('rtc_set', 5000), get(), w.r[0]), (0, (0, 5000), 0x0C)); clean('lost clock', w)
    late = []                                                            # every register read takes 76 ms here, so the second changes in between
    for k in range(40): w.now += 1300; w.rtc_open(sec(2026, 12, 31, 23, 59, 59)); w.slow = 2500; e, v = get(); late.append((e, 0 <= w.base + w.now // 32768 - v <= 1))
    w.slow = 0; check('read across midnight, 40 moments', late, [(0, True)] * 40)
    w = Watch(); w.stuck = True; check('busy for ever', [w.call('rtc_set', 5), w.call('rtc_get', BUF), w.call('rtc_alarm_clear')], [1, 1, 1]); check('nothing written then', w.w, {}); clean('busy', w)
    w.frozen = True; check('busy for ever while the timer stands still', w.call('rtc_get', BUF), 1)
    w = Watch(); w.call('rtc_set', 100); check('alarm in the past refused', w.call('rtc_alarm_set', 99), 3)
    check('alarm set', (w.call('rtc_alarm_set', 160), w.r[0], w.r[8] & 1, w.r[0x10] & 0x7F), (0, 0x0D, 1, 0x10))
    check('stored values of the old software kept', [w.r[k] >> 8 for k in range(0x30, 0x4C, 4)], [0xAB] * 7)
    check('silent before', w.call('rtc_alarm_rang'), 0); w.now += 32768 * (160 - w.base - w.now // 32768); check('rings', w.call('rtc_alarm_rang'), 1)
    check('alarm cleared', (w.call('rtc_alarm_clear'), w.r[0], w.r[8] & 1, w.call('rtc_alarm_rang')), (0, 0x0C, 0, 0)); check('watch stayed on', w.off, False); clean('alarm', w)

if __name__ == '__main__': storage(); clock(); print(f'\nAll {count} checks are right.')
