#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Does the original still read anything in the room that patch.py has freed? Builds an image from the backup and the list of changes, fills all that is
still free with DE (as code an instruction that does not exist, as an address nowhere) and uses the original like a person: home screen, all pages of the main
menu, each of its 29 entries, an incoming and an outgoing call, file manager, and the nine old games, which on the watch nobody can open any more.
Every access to that room is noted, and every address in it that is given to a part of the chip (picture engine, sound). A new machine for each scene.

  python3 room.py BACKUP CHANGES.json --brom brom.bin --out FOLDER [--chip CHIP.img] [--only NAME,NAME] [--jobs 8]
  python3 room.py BACKUP --untouched --only game3,game8 --brom brom.bin --out FOLDER

--chip       copy of a storage chip, see chip.py. Without it an invented one with two folders is used
--untouched  the backup as it is, nothing freed or filled. Shows that this test sees an access: the games read their pictures and sounds there
--jobs       scenes at the same time. Too many for the PC and each tick does less, because the emulator is timed by the clock of the PC"""
import collections, json, multiprocessing, struct, sys
from home import *
from chip import Chip

APPS = 0x1013022C                               # the main menu: function, picture and number, text, 0, 0. 29 entries of 20 bytes
ENTRIES = ('theme player contacts games camera photos video pedometer travel dial calls alarm timetools calculator calendar torch settings tools recorder music '
           'stopwatch timer audiobook learn_cards learn_animals learn_colours learn_vegetables learn_fruits habits').split()
GAMES = 0x1042B084, 0x1042B090, 0x1042B09C, 0x1042B0B4, 0x1042B0A8, 0x1042B17C, 0x1042BED4, 0x1042BEC4, 0x1042BECC     # 1 to 9 of the list of games
SCENES = ['home', 'menu', 'incoming', 'outgoing', 'files', *ENTRIES, *[f'game{i + 1}' for i in range(len(GAMES))]]
KEPT = ('pictures that stay', 0x138C14, 0x15CC1C), ('large pictures that stay', 0x161780, 0x17F034), ('tables', 0x10C97C, 0x10FD00)      # must be read, otherwise the test proves nothing


def filled(backup, changes, untouched):
    """the image, the freed room that is still free, and what of it our own program has taken. untouched: the room that sounds and pictures of the games have in the backup"""
    img = load_patch(); img = img.Image(backup); steps = [(c, Path(name).resolve().parent) for name in changes for c in json.loads(Path(name).read_text())]
    for c, folder in [({'do': 'games'}, Path('.'))] if untouched else steps: img.step(c, folder)
    new, parts, own = bytearray(img.finish()), [], []
    for a, b in img.space:
        while a < b:
            x, y = min(((x, y) for k, x, y, _ in img.claims if k == 'flash' and x < b and y > a), default=(b, b))
            if x > a: new[a:x] = b'\xDE' * (x - a); parts.append((a, x))
            if y > x: own.append((x, y))
            a = max(a, y)
    return (backup if untouched else bytes(new)), parts, own


def invented(path):
    """a storage chip of 32 MB with one FAT16 part, two folders and one file"""
    at, blocks, per, root, fat = 32, 65536, 4, 512, 64; data = at + 1 + 2 * fat + root // 16; b = bytearray((at + blocks) * 512)
    struct.pack_into('<B3sB3sII', b, 446, 0, b'\1\1\0', 6, b'\xfe\xff\xff', at, blocks); b[510:512] = b'\x55\xaa'
    struct.pack_into('<3s8sHBHBHHBHHHII', b, at * 512, b'\xeb\x3c\x90', b'INVENTED', 512, per, 1, 2, root, 0, 0xF8, fat, 63, 255, at, blocks); b[at * 512 + 36:at * 512 + 62] = struct.pack('<BBBI11s8s', 0x80, 0, 0x29, 1, b'WATCH      ', b'FAT16   ')
    b[at * 512 + 510:at * 512 + 512] = b'\x55\xaa'; place = lambda c: (data + (c - 2) * per) * 512
    for k in (0, 1): struct.pack_into('<5H', b, (at + 1 + k * fat) * 512, 0xFFF8, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF)
    entry = lambda name, kind, first, size: struct.pack('<11sB8xHHHHI', name, kind, 0, 0x6000, 0x5CA4, first, size)
    o = (at + 1 + 2 * fat) * 512
    for i, e in enumerate((entry(b'WATCH      ', 8, 0, 0), entry(b'AUDIO      ', 16, 2, 0), entry(b'PHOTOS     ', 16, 3, 0))): b[o + 32 * i:o + 32 * i + 32] = e
    for c in (2, 3): b[place(c):place(c) + 64] = entry(b'.          ', 16, c, 0) + entry(b'..         ', 16, 0, 0)
    b[place(2) + 64:place(2) + 96] = entry(b'SONG    MP3', 32, 4, 600); path.write_bytes(b); return path


class Spied(Watch):
    """notes who touches the freed room"""
    def __init__(s, image, brom, room, own, chip):
        super().__init__(image, brom, {}); s.exceptions = True; s.room, s.own, s.seen, s.reads_kept, s.handlers, s.sounds, s.calls, s.taken = room, own, collections.OrderedDict(), collections.Counter(), {}, collections.Counter(), False, []
        s.chip = Chip(s, chip)
        for a, b in room:
            for base in (0x10000000, 0x90000000) if b <= PACKED else (0x90000000,):             # above it 0x1....... shows the unpacked code, not the flash
                for kind in (unicorn.UC_HOOK_MEM_READ, unicorn.UC_HOOK_CODE): s.uc.hook_add(kind, s._touch, begin=base + a, end=base + b - 1)
        for name, a, b in KEPT: s.uc.hook_add(unicorn.UC_HOOK_MEM_READ, lambda uc, t, at, n, v, _, name=name: s.reads_kept.update((name,)), begin=0x10000000 + a, end=0x10000000 + b - 1)
        s.at(0x1037D530, lambda: s.handlers.__setitem__(s.arg(0) & 0xFFFF, s.arg(1))); s.at(0x1036FD32, lambda: s.handlers.__setitem__(s.arg(1) & 0xFFFF, s.arg(0)))      # which function gets which message
        s.at(0x10377BD8, lambda: s.sounds.update((s.arg(0),)))          # "where is sound number n"
        s.at(0x10303150, s._no_radio); s.stub(0x1037154C, 0)            # the filter of the original for callers: let all pass
        s.reads[0xA0030018] = 0                 # the original stops when it reads 0xFFA there (0x1000B414). Nobody simulates it, so by chance it did

    def _touch(s, uc, *a):
        if s.pc >> 28 == 1 and any(x <= s.pc & 0x0FFFFFFF < y for x, y in s.own): return               # Owl Watch itself: it copies its 16 KB of content with the unused rest
        at = a[1] if len(a) == 5 else a[0]; k = f'{s.pc:#x}', f'{s.lr:#x}'; e = s.seen.setdefault(k, [0, at, at]); e[0] += 1; e[1], e[2] = min(e[1], at), max(e[2], at)

    def _write(s, uc, off, n, v, base):
        """0xA01408xx holds commands for the flash chip, no addresses"""
        if n == 4 and v >> 28 in (1, 9) and off >> 8 != 0x1408 and any(a <= v & 0x0FFFFFFF < b and (b <= PACKED or v >> 28 == 9) for a, b in s.room): s.seen.setdefault((f'register {base + off:#x}', f'{s.pc:#x}'), [0, v, v])[0] += 1
        super()._write(uc, off, n, v, base)

    def _no_radio(s):
        """a message of the user interface. In a call the ones to the phone task (0x10) are taken out: there is no radio here, the answers come by hand"""
        if s.calls and s.r16(s.arg(0) + 2) == 0x10: s.taken.append(hex(s.r16(s.arg(0) + 6))); s.uc.reg_write(R[0], 1); s.uc.reg_write(PC, s.lr)

    def sim(s):
        """a SIM card is there and the network too"""
        s.calls = True
        for a, v in ((0xF0170949, 1), (0xF0175DAD, 1), (0xF0170969, 3)): s.uc.mem_write(a, bytes([v]))

    def message(s, number, body, n):
        """a message of the phone task, given to the function that the original has set for it"""
        p = 0xF01A1D00; s.uc.mem_write(p, struct.pack('<BBH', 1, 0, n) + bytes(body).ljust(n, b'\0')); s.mmi(s.handlers[number] & ~1, p, 0x10); s.tick(30)

    def mmi(s, f, *a, wait=8000): return super().mmi(f, *a, wait=wait)          # the camera page waits long for a camera that is not here

    def swipe(s, x0, x1, y=140):
        s.pen(x0, y, 0)
        for i in range(1, 7): s.pen(x0 + (x1 - x0) * i // 6, y, 2)
        s.pen(x1, y, 1); s.tick(150)

    def to_home(s):
        s.hold = True; s.start(); s.button = False; s.tick(150)              # button held: if Owl Watch is in this image it stays away
        for _ in range(3):
            if s.screen() == ALARM: s.tap(45, 267); s.tick(60)              # the clock of this script jumps at the start, so an alarm of the backup rings
        s.mmi(0x100893B4, 0x9639); s.tick(60)


def scene(job):
    """one scene. Unicorn sometimes says "instruction does not exist" at a good one, always 0x1007E9C0, or loses a task, with the backup as it is too. Then once more"""
    for tries in range(1, 7):
        try: name, end, *rest = play(job)
        except Exception as x: name, end, *rest = job[0], repr(x)[:200], [], [], {}, {}
        if end[:4] == 'good' or rest[1]: break
    return name, end + (f', try {tries}' if tries > 1 else ''), *rest


def play(job):
    """one machine, one scene. Gives its name, how it ended, pictures, who touched the room, readings elsewhere, sounds"""
    name, image, brom, room, own, chip, out = job; shots = []; w = Spied(image, brom, room, own, chip); w.to_home()
    def shot(n): p = out / f'{name}_{len(shots)}_{n}.png'; w.png(p); shots.append(p)
    def function(entry): return struct.unpack_from('<I', image, APPS - 0x10000000 + 20 * ENTRIES.index(entry))[0] & ~1
    def body(n, **k):
        b = bytearray(n)
        for i, v in k.items(): b[int(i[1:])] = v
        return b
    def poke():
        """what a curious child does: some taps, swipes and the button"""
        for x, y in ((120, 90), (60, 200), (180, 200), (120, 262)): w.tap(x, y); w.tick(60)
        shot('taps'); w.swipe(200, 30); w.swipe(120, 121, 200); w.tick(100)
    end = 'good'
    try:
        if name == 'home':
            shot('home'); w.swipe(200, 30); shot('left'); w.mmi(0x1037A460); w.tick(30); w.swipe(30, 200); shot('right'); w.mmi(0x1037A460); w.tick(3030); shot('dark'); w.press(); w.tick(100); shot('light')
        elif name == 'menu':
            w.mmi(0x10411660); w.tick(100)
            for i in range(7): shot(f'page{i}'); w.swipe(200, 30)
        elif name == 'incoming':
            number = b'01701234567'; b = body(0x1FC, _0=1, _1=0x81, _2=len(number), _177=0x5A); b[3:3 + len(number)] = number; w.sim()
            w.message(0x39C8, b, 0x200); w.message(0x39BB, bytes([1, 0x81, len(number)]) + number + b'\0', 0x40); w.tick(400); shot('rings')
            w.tap(80, 207); w.tick(60); w.message(0x3843, bytes(4), 0x40); w.tick(400); shot('talks')       # the green button
            w.message(0x39BE, struct.pack('<BBH', 1, 0, 0x10), 0x40); w.tick(300); shot('ended'); w.tick(600); shot('after')
        elif name == 'outgoing':
            w.sim(); p = 0xF01A1D00; w.uc.mem_write(p, '0123456\0'.encode('utf-16-le')); w.mmi(0x10376C80, p); w.tick(200); shot('dials')
            w.message(0x384F, body(0x60, _0=1, _7=4), 0x80); w.message(0x39C9, body(0x60, _0=1, _1=0x82), 0x80); w.message(0x39B9, body(0x60, _0=2), 0x80); w.tick(200); shot('rings there')
            w.message(0x39BC, body(0x100, _87=1), 0x120); w.tick(400); shot('talks'); w.message(0x39BE, struct.pack('<BBH', 1, 0, 0x10), 0x40); w.tick(300); shot('ended'); w.tick(600); shot('after')
        elif name == 'files':
            w.mmi(0x10411660); w.tick(60); w.mmi(function('tools')); w.tick(200); w.tap(120, 142); w.tick(300); shot('drives')      # third line: file manager
            for y in (178, 178, 134, 134): w.tap(120, y); w.tick(250); shot('open')
            w.tap(40, 270); w.tick(200); shot('options'); w.tap(200, 270); w.tick(100); w.press(); w.tick(100); shot('back')
        elif name[:4] == 'game' and name[4:].isdigit():
            w.mmi(0x10411660); w.tick(60); w.mmi(GAMES[int(name[4:]) - 1])      # directly. On the watch its place in the list opens Owl Watch
            w.tick(200); shot('start')
            for _ in range(3):
                w.tap(120, 54); w.tap(40, 268); w.tick(200); shot('new game')          # first line of its menu, then OK
                for x in (40, 200, 40, 120): w.tap(x, 200); w.tick(120)
                shot('plays'); poke(); w.tick(300)
        else:
            w.mmi(0x10411660); w.tick(60); w.mmi(function(name)); w.tick(300); shot('open'); poke(); w.tick(200); shot('later'); w.press(); w.tick(100); w.mmi(0x1037A460); w.tick(60); shot('home')
    except Exception as x: end = repr(x)[:200]; shot('stopped')
    return name, end, [str(p) for p in shots], [(*k, *v) for k, v in w.seen.items()], dict(w.reads_kept), dict(w.sounds)


def main():
    a = arguments(__doc__, (('--chip', dict(type=Path)), ('--untouched', dict(action='store_true')), ('--only', dict(default='')), ('--jobs', dict(type=int, default=2))))
    backup = a.image[0].read_bytes(); image, room, own = filled(backup, a.image[1:], a.untouched); log = open(a.out / 'room.log', 'a')
    def say(*x): print(*x, flush=True); print(*x, file=log, flush=True)
    say('looked at: ' + ', '.join(f'{x:#x} to {y:#x} ({(y - x) / 1024:.1f} KB)' for x, y in room if y - x > 64) + (f'. Filled with DE: {sum(y - x for x, y in room)} bytes' if not a.untouched else '. The backup as it is, nothing filled'))
    names = [x for x in SCENES if not a.only or x in a.only.split(',')]; bad = []; chip = a.chip or invented(a.out / f'chip_{names[0]}.img'); brom = a.brom.read_bytes()
    with multiprocessing.Pool(min(a.jobs, len(names))) as pool:
        for name, end, shots, seen, kept, sounds in pool.imap(scene, [(x, image, brom, room, own, chip, a.out) for x in names]):
            good = end[:4] == 'good' and all(kept.get(n) for n, _, _ in KEPT)
            say(f'{"touched" if seen else "clean  " if good else "BROKEN "} {name:16} {end}. Read elsewhere: ' + ', '.join(f'{n} {k}' for n, k in kept.items()) + f'. Sounds asked for: {" ".join(hex(x) for x in sounds)}')
            if a.untouched and seen: say('           ' + ', '.join(f'{sum(e[2] for e in seen if u <= e[3] & 0x0FFFFFFF < v)} times in {u:#x} to {v:#x}' for u, v in room))
            else:
                for who, back, count, x, y in seen: say(f'           {count} times by {who}, called from {back}, {x:#x} to {y:#x}')
            if seen or not good: bad.append(name)
    say(f'NOBODY has touched the freed room in {len(names)} scenes' if not bad else 'TOUCHED or broken: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__':
    sys.exit(main())
