#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests of patch.py with a made up image:  python3 test_patch.py

Nothing in the made up image comes from a watch. The packed code is checked with a second unpacker that is written differently. With
STOCK_FW=/path/to/firmware_original.bin a few more tests run on the owner's own backup, which is only read. unicorn is optional."""
import contextlib, hashlib, io, json, lzma, os, random, struct, sys, tempfile, unittest
from dataclasses import replace
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))
import patch
from patch import FLASH, Image, Layout, Refused

PAIRS, HEAD, WIDTH = 400, 0x20C090, (4, 6, 8, 9, 10, 11, 12)
CODE = 0x1022A000


def noise(tag, n):
    return hashlib.shake_128(b'owl patch test ' + tag.encode()).digest(n)


def translate(half, off):
    """calls inside of 64 bytes count from the start of the code, as the original packer stores them"""
    w, i = list(struct.unpack('<32H', half)), 0
    while i < 31:
        if w[i] & 0xF800 == 0xF000 and w[i + 1] & 0xE800 == 0xE800 and w[i + 1] & 0xF800 != 0xF000:
            v = (w[i] % 2048 * 4096 + w[i + 1] % 2048 * 2 + off + 2 * i + 2) % 0x800000
            w[i], w[i + 1] = 0xF000 + v // 4096, w[i + 1] // 2048 * 2048 + v % 4096 // 2
            i += 1
        i += 1
    return w


def make_packed(code, words):
    """bits as text: slow, simple and not the way patch.py does it"""
    where, start = {}, 0
    for g, n in enumerate(WIDTH):
        for i in range(1 << n):
            where.setdefault(words[start + i], f'{g:03b}{i:0{n}b}')
        start += 1 << n
    data, places = b'', []
    for off in range(0, len(code), 64):
        t = ''.join(where.get(w) or f'111{w:016b}' for w in translate(code[off:off + 64], off))
        t += '0' * (-len(t) % 8)
        places.append((len(data), len(t) // 8))
        data += bytes(int(t[i:i + 8], 2) for i in range(0, len(t), 8))
    return data, [(places[i][0], places[i][1]) for i in range(0, len(places), 2)]


def unpack_all(img, lay):
    """second unpacker for the whole code, only with what the chip gets: map, dictionary, widths"""
    _, first, mp, dic = struct.unpack_from('<8s3I', img, lay.packed_head)
    first, mp, dic = first - FLASH, mp - FLASH, dic - FLASH
    out = b''
    for i in range(PAIRS):
        v = struct.unpack_from('<I', img, mp + 4 * i)[0]
        for h, at in enumerate((v & 0x3FFFFFF, (v & 0x3FFFFFF) + (v >> 26) + 13)):
            t, w = ''.join(f'{b:08b}' for b in img[at:at + 80]), []
            while len(w) < 32:
                g = int(t[:3], 2); n = 16 if g == 7 else WIDTH[g]; x = int(t[3:3 + n], 2); t = t[3 + n:]
                w.append(x if g == 7 else struct.unpack_from('<H', img, dic + 2 * (sum(1 << k for k in WIDTH[:g]) + x))[0])
            j, off = 0, 128 * i + 64 * h
            while j < 31:
                if w[j] & 0xF800 == 0xF000 and w[j + 1] >> 11 in (0x1F, 0x1D):
                    d = (w[j] % 2048 * 4096 + w[j + 1] % 2048 * 2 - off - 2 * j - 2) % 0x800000
                    w[j], w[j + 1] = 0xF000 + d // 4096, w[j + 1] // 2048 * 2048 + d % 4096 // 2
                    j += 1
                j += 1
            out += struct.pack('<32H', *w)
    return out


def made_up():
    """4 MB with the same map as the real one and noise inside"""
    rnd, lay = random.Random(7), Layout()
    d = bytearray(b'\xff' * lay.size)
    for a, b in ((0, 0x9BC4), (0xA000, 0x1DD9E0), (0x1DDDE0, HEAD), (0x3D5000, 0x400000)):
        d[a:b] = noise(hex(a), b - a)
    # packed code: words that occur often are in the dictionary
    words = rnd.sample([w for w in range(0xF000)], sum(1 << n for n in WIDTH))
    code = bytearray()
    for _ in range(PAIRS * 64):
        code += struct.pack('<H', words[min(int(rnd.expovariate(1 / 700)), len(words) - 1)] if rnd.random() < 0.97 else rnd.randrange(0xE800))
    for at, to in ((0x100, 0x10050000), (0x13E, 0x1022B000), (0x17C, 0x1022A200), (0x1BE, 0x10012344)):        # two of them across blocks
        code[at:at + 4] = patch.bl(CODE + at, to)
    struct.pack_into('<4I', code, 0x610, lay.pool[1], 0, lay.pool[3], 0)
    data, places = make_packed(bytes(code), words)
    first = HEAD + 0x28; mp = first + len(data) + 3 & ~3; dic = mp + 4 * (PAIRS + 1)
    d[HEAD:first] = struct.pack('<8s3I7HHI', b'ALICE_2\0', FLASH + first, FLASH + mp, FLASH + dic, *WIDTH, 9, 64)
    d[first:mp] = data.ljust(mp - first, b'\0')
    for i, (a, n) in enumerate(places + [(len(data), 13)]):
        struct.pack_into('<I', d, mp + 4 * i, first + a | n - 13 << 26)
    d[dic:dic + 2 * len(words)] = struct.pack(f'<{len(words)}H', *words)
    # languages: numbers first, then texts, back to back
    at, parts = 0x183510, {}
    for kind in ('n', 't'):
        for i in range(24):
            if (kind, i) != ('n', 22):
                n = rnd.randrange(900, 5000) | 3; parts[kind, i] = (at, n); d[at:at + (n + 3 & ~3)] = noise(f'{kind}{i}', n).ljust(n + 3 & ~3, b'\0'); at += n + 3 & ~3
    for i in range(24):
        a, n = parts['t', i]; b, m = parts.get(('n', i), (-FLASH, 0))
        struct.pack_into('<12I', d, lay.texts + 0x30 * i, i, 1, 2, 3, 4, 5, a + FLASH, 9, n, b + FLASH, 9, m)
    d[lay.text_menu:lay.text_menu + 32] = b'\1' * 22 + b'\0' * 10
    # sounds and pictures: a head with the length, the data behind it, the next one at a multiple of 4. The last pictures end where the languages begin
    put = lambda at, v: struct.pack_into(f'<{len(v)}I', d, at, *v); table, first, end, empty = lay.sounds; at, places = empty + 8, [empty - 8, empty, empty, empty]
    d[empty - 8:empty + 8] = bytes(16); media = {}
    for i in range(first, end):
        n = rnd.randrange(50, 6000); places.append(at); media['s', i] = at, n; media['s end'] = at + 8 + n; d[at:at + 8 + n] = b'\5' + n.to_bytes(3, 'little') + bytes(4) + noise(f's{i}', n); at += 8 + n + 3 & ~3
    put(table, [FLASH + x for x in places])
    table, count, first, end, empty = lay.pictures; ref = [FLASH + empty] * count; at, where = 0x138C14, []
    d[empty:empty + 8] = b'\x28' + bytes(7)
    for g in range(lay.groups[1]):                                                 # the last 9 groups belong to the games
        n = rnd.randrange(1, 5); items = [b'\x34\1' + noise(f'g{g} {k}', rnd.randrange(8, 400)) for k in range(n)]; b = b''.join(struct.pack('>I', len(x)) + x for x in items)
        z = lzma.compress(b, format=lzma.FORMAT_ALONE); d[at:at + 4 + len(z)] = struct.pack('>2H', len(b), len(z)) + z; where.append(at); media['group end'] = at + 4 + len(z); at += 4 + len(z) + 3 & ~3
        for k, x in enumerate(items):
            i = 10 + 5 * g + k if g < lay.groups[1] - 9 else first + 5 * (g - lay.groups[1] + 9) + k
            if i == lay.picture_keep[0] or i in media: continue
            ref[i] = 0xB0000000 | g << 6 | k << 1 | 1; media[i] = x
        if g == lay.groups[1] - 4: ref[lay.picture_keep[0]] = 0xB0000000 | g << 6 | 1; media[lay.picture_keep[0]] = items[0]
    put(lay.groups[0], [FLASH + x for x in where]); media['group'] = where
    big = lambda at, tag, n: d.__setitem__(slice(at, at + 8 + n), b'\x34\1' + n.to_bytes(3, 'little') + noise(tag, 3 + n))
    big(0x165000, 'stays', 3000); ref[5] = FLASH + 0x165000; at = 0x183510
    for i in (end - 1, end - 2, end - 3): n = rnd.randrange(900, 4000); at -= 8 + n + 3 & ~3; media.setdefault('big end', at + 8 + n); big(at, f'big{i}', n); ref[i] = FLASH + at
    put(table, ref); media['big'], media['ref'] = at, ref
    prints = tuple((a, b, hashlib.sha256(d[a:b]).hexdigest()) for a, b, _ in lay.prints)
    return bytes(d), replace(lay, prints=prints), bytes(code), parts, media


OLD, LAY, PLAIN_CODE, PARTS, MEDIA = made_up()


def build(*steps, folder='.'):
    img = Image(OLD, LAY)
    for s in steps:
        img.step(s, Path(folder))
    return img, img.finish()


class Patch(unittest.TestCase):
    def refused(self, text, *steps, folder='.'):
        with self.assertRaises(Refused) as e:
            build(*steps, folder=folder)
        self.assertIn(text, str(e.exception))

    def test_made_up_code(self):
        self.assertEqual(unpack_all(OLD, LAY), PLAIN_CODE)

    def test_nothing_changes_nothing(self):
        img, new = build()
        self.assertEqual(new, OLD); self.assertEqual(img.pieces, [])

    def test_other_version(self):
        for at in (0x5, 0x9000, 0xA104, 0x123456, 0x300000, 0x3C9100):
            bad = bytearray(OLD); bad[at] ^= 1
            with self.assertRaises(Refused): Image(bytes(bad), LAY)
        own = bytearray(OLD); own[0x3E0000:0x3E0010] = b'my own IMEI file'         # differs from watch to watch
        self.assertEqual(Image(bytes(own), LAY).finish(), bytes(own))
        with self.assertRaises(Refused): Image(OLD[:-1], LAY)

    def test_forbidden_places(self):
        self.refused('bootloaders', {'do': 'bytes', 'at': '0x10002400', 'new': '00'})
        self.refused('bootloaders', {'do': 'bytes', 'at': '0x1000A5AF', 'new': '0000'})
        self.refused('file system', {'do': 'bytes', 'at': '0x903D5000', 'new': '00'})
        self.refused('file system', {'do': 'bytes', 'at': '0x903D4FFF', 'new': '0000'})
        self.refused('packed code', {'do': 'bytes', 'at': '0x1020C0C0', 'new': '00'})
        self.refused('packed code', {'do': 'bytes', 'at': '0x9020C08F', 'new': '0000'})
        self.refused('not in the software', {'do': 'bytes', 'at': '0xF0001000', 'new': '00'})

    def test_expectations(self):
        self.refused('not what was expected', {'do': 'words', 'at': '0x10020000', 'old': ['0x1'], 'new': ['0x2']})
        self.refused('overlaps', {'do': 'bytes', 'at': '0x10020000', 'new': '0011'}, {'do': 'bytes', 'at': '0x10020001', 'new': '22'})
        self.refused('longer', {'do': 'text', 'at': '0x10020000', 'old': 'ab', 'new': 'abc'})
        self.refused('unknown step', {'do': 'magic'})
        self.refused('is missing', {'do': 'bytes', 'new': '00'})
        self.refused('no BL', {'do': 'call', 'at': '0x10020000', 'to': '0x10030000'}) if patch.bl_target(0, OLD[0x20000:0x20004]) is None else None
        self.refused('known name', {'do': 'jump', 'at': '0x10020000', 'to': 'nobody'})

    def test_one_piece(self):
        before = OLD[0x20010:0x20018]
        img, new = build({'do': 'words', 'at': '0x10020010', 'old': [struct.unpack_from('<I', before)[0]], 'new': ['0x12345678', '0x9ABCDEF0']})
        self.assertEqual(img.pieces, [0x20000]); self.assertEqual(new[0x20010:0x20018], bytes.fromhex('78563412f0debc9a'))
        self.assertEqual(new[:0x20010] + new[0x20018:], OLD[:0x20010] + OLD[0x20018:])

    def test_calls(self):
        for at, to in ((0x10010000, 0x1000A5B0), (0x1022A000, 0x101B0000), (0x10012346, 0x10410001), (0x10400000, 0x1000FFFE)):
            self.assertEqual(patch.bl_target(at, patch.bl(at, to)), to & ~1)
        with self.assertRaises(Refused): patch.bl(0x10000000, 0x10400004)

    def test_jump(self):
        at = next(a for a in range(0x20000, 0x30000, 4) if all(OLD[a + i] != 0xB5 for i in range(3, 16, 2)))
        for off, size in ((0, 12), (2, 14)):
            img, new = build({'do': 'jump', 'at': FLASH + at + off, 'to': '0x101B0000'})
            self.assertEqual([i for i in range(len(new)) if new[i] != OLD[i]][-1] < at + off + size, True)
            self.assertEqual(struct.unpack_from('<I', new, at + off + size - 4)[0], 0x101B0001)
            self.run_jump(new, FLASH + at + off)
        bad = bytearray(OLD); bad[at + 7] = 0xB5
        lay = replace(LAY, prints=tuple((a, b, hashlib.sha256(bad[a:b]).hexdigest()) for a, b, _ in LAY.prints))
        with self.assertRaises(Refused): Image(bytes(bad), lay).step({'do': 'jump', 'at': FLASH + at, 'to': '0x101B0000'})

    def run_jump(self, new, at):
        try:
            import unicorn as u
            from unicorn import arm_const as r
        except ImportError:
            return
        m = u.Uc(u.UC_ARCH_ARM, u.UC_MODE_THUMB); m.mem_map(FLASH, 0x400000); m.mem_write(FLASH, new); m.mem_map(0x70000000, 0x1000)
        regs = {r.UC_ARM_REG_R0 + i: 0x1111 * (i + 1) for i in range(8)} | {r.UC_ARM_REG_LR: 0x10011111, r.UC_ARM_REG_SP: 0x70000800}
        for k, v in regs.items(): m.reg_write(k, v)
        m.emu_start(at | 1, 0x101B0000, count=10)
        self.assertEqual(m.reg_read(r.UC_ARM_REG_PC) & ~1, 0x101B0000)
        self.assertEqual({k: m.reg_read(k) for k in regs}, regs)                  # nothing but the place has changed

    def test_packed_in_place_and_moved(self):
        img, new = build({'do': 'bytes', 'at': CODE + 0x2002, 'new': PLAIN_CODE[0x2000:0x2002].hex()})          # a common word: same or less room
        want = bytearray(PLAIN_CODE); want[0x2002:0x2004] = PLAIN_CODE[0x2000:0x2002]
        self.assertEqual(unpack_all(new, LAY), bytes(want))
        rare = bytes.fromhex('01f702f703f704f705f706f707f708f7') * 5              # words that are in no dictionary, across three pairs
        img, new = build({'do': 'bytes', 'at': CODE + 0x3070, 'new': (rare * 2)[:150].hex()})
        want = bytearray(PLAIN_CODE); want[0x3070:0x3070 + 150] = (rare * 2)[:150]
        self.assertEqual(unpack_all(new, LAY), bytes(want))
        self.assertTrue([m for m in img.moved if m[3]])
        self.assertTrue(all(LAY.free[0] <= m[3] < LAY.free[1] for m in img.moved if m[3]))
        self.assertTrue(set(img.pieces) <= {a & ~0xFFF for i, _, n, at in img.moved for a in (img.packed.entry(i)[0], img.packed.entry(i)[0] + 110, at or 0, img.packed.map + 4 * i)} - {0})

    def test_packed_calls(self):
        for at in (0x100, 0x13E, 0x17C, 0x1BE):
            old = patch.bl_target(CODE + at, PLAIN_CODE[at:at + 4])
            img, new = build({'do': 'call', 'at': CODE + at, 'old': old, 'to': '0x101A0000'})
            got = unpack_all(new, LAY)
            self.assertEqual(patch.bl_target(CODE + at, got[at:at + 4]), 0x101A0000)
            self.assertEqual(got[:at] + got[at + 4:], PLAIN_CODE[:at] + PLAIN_CODE[at + 4:])
            self.refused('goes to', {'do': 'call', 'at': CODE + at, 'old': old + 2, 'to': '0x101A0000'})

    def test_every_block_packs_the_same(self):
        p = patch.Packed(OLD, LAY)
        self.assertEqual(p.count, PAIRS)
        for i in range(PAIRS):
            data, first = p.pack(i, p.unpack(i)); a, n = p.entry(i)
            self.assertEqual((OLD[a:a + len(data)], n), (data, first))

    def test_languages(self):
        img, new = build({'do': 'languages'})
        def text(i, at):
            a, n = struct.unpack_from('<I', new, LAY.texts + 0x30 * i + at)[0], struct.unpack_from('<I', new, LAY.texts + 0x30 * i + at + 8)[0]
            return new[a - FLASH:a - FLASH + n] if a else None
        old = lambda k, i: OLD[PARTS[k, i][0]:PARTS[k, i][0] + PARTS[k, i][1]] if (k, i) in PARTS else None
        for i in range(24):
            j = i if i in (0, 8, 22, 23) else 0
            self.assertEqual((text(i, 0x18), text(i, 0x24)), (old('t', j), old('n', j)))
        self.assertEqual(list(new[LAY.text_menu:LAY.text_menu + 24]), [1] * 9 + [0] * 15)
        a, b = img.space[0]
        self.assertEqual(b, max(x + n for x, n in PARTS.values()) & ~3)          # not one byte more: in the original a font begins right behind the last text
        kept = sum(n + 3 & ~3 for (k, i), (x, n) in PARTS.items() if i in (0, 8, 22, 23))
        self.assertEqual(a, 0x183510 + kept)
        for i in range(24):                                                       # no entry leads into the free place
            for at in (0x18, 0x24):
                x = struct.unpack_from('<I', new, LAY.texts + 0x30 * i + at)[0]
                self.assertFalse(x and a <= x - FLASH < b)

    def test_games(self):
        img, new = build({'do': 'games'}); at = lambda x: struct.unpack_from('<I', new, x)[0]; table, first, end, empty = LAY.sounds
        for i in range(end):
            self.assertEqual(at(table + 4 * i), struct.unpack_from('<I', OLD, table + 4 * i)[0] if i < first else FLASH + empty)
        self.assertEqual(new[empty:empty + 8], bytes(8))
        table, count, first, end, empty = LAY.pictures; keep = LAY.picture_keep[0]
        for i in range(count):
            if i == keep: x = at(table + 4 * i) - FLASH; self.assertEqual(new[x:x + len(MEDIA[i])], MEDIA[i]); self.assertEqual(x % 4, 0)
            else: self.assertEqual(at(table + 4 * i), FLASH + empty if i in range(first, end) else MEDIA['ref'][i])
        groups = MEDIA['group'][-9:]; size = len(MEDIA[keep]) + 3 & ~3
        self.assertEqual(img.space, [(LAY.sounds[3] + 8, MEDIA['s end'] & ~3), (groups[0] + size, MEDIA['group end'] & ~3), (MEDIA['big'], MEDIA['big end'] & ~3), LAY.free])
        self.assertEqual([at(LAY.groups[0] + 4 * g) - FLASH for g in range(LAY.groups[1])], MEDIA['group'][:-9] + [MEDIA['group'][-10]] * 9)
        for i in range(count):                                                    # nothing leads into the free places, and all else is as before
            self.assertFalse(any(a <= at(table + 4 * i) - FLASH < b for a, b in img.space))
        self.assertEqual({i & ~0xFFF for i in range(len(new)) if new[i] != OLD[i]}, set(img.pieces))
        self.assertEqual(new[0x110000:groups[0]], OLD[0x110000:groups[0]]); self.assertEqual(new[0x183510:], OLD[0x183510:])

    def test_games_and_languages(self):
        img, new = build({'do': 'games'}, {'do': 'languages'}); old, _ = build({'do': 'languages'})
        self.assertEqual(img.space[0], (old.space[0][0] - 0x183510 + MEDIA['big'], old.space[0][1])); self.assertEqual(len(img.space), 4)      # one piece more in front
        for i in (0, 8, 22, 23):
            for a in (0x18, 0x24):
                x, y = (struct.unpack_from('<I', f, LAY.texts + 0x30 * i + a)[0] for f in (new, OLD)); n = struct.unpack_from('<I', OLD, LAY.texts + 0x30 * i + a + 8)[0]
                if y: self.assertEqual(new[x - FLASH:x - FLASH + n], OLD[y - FLASH:y - FLASH + n])
        other, _ = build({'do': 'languages'}, {'do': 'games'}); self.assertAlmostEqual(sum(b - a for a, b in other.space), sum(b - a for a, b in img.space), delta=4)      # the other order works too

    def test_games_refused(self):
        table, count, first, end, empty = LAY.pictures
        def changed(at, v):
            bad = bytearray(OLD); struct.pack_into('<I', bad, at, v)
            lay = replace(LAY, prints=tuple((a, b, hashlib.sha256(bad[a:b]).hexdigest()) for a, b, _ in LAY.prints)); return Image(bytes(bad), lay)
        for at, v in ((table + 4 * 5, FLASH + MEDIA['big'] + 100),                # a picture that stays lies between those of the games
                      (table + 4 * (end - 1), FLASH + 0x165000), (LAY.sounds[0] + 4, FLASH + MEDIA['s', 5][0]), (LAY.sounds[0] + 4 * 6, FLASH + MEDIA['s', 6][0] + 4)):
            with self.assertRaises(Refused) as e: changed(at, v).step({'do': 'games'})
            self.assertIn('makes no sense', str(e.exception))
        img = changed(table + 4 * 7, 0xB0000000 | (LAY.groups[1] - 1) << 6 | 1); img.step({'do': 'games'})       # another picture lies in the last group: this group stays
        self.assertEqual(img.space[1][1] + 3 & ~3, MEDIA['group'][-1])

    def test_memory(self):
        _, new = build({'do': 'memory', 'size': '0x70000'})
        got = unpack_all(new, LAY)
        self.assertEqual(struct.unpack_from('<I', got, 0x610)[0], LAY.pool[1] + 0x70000)
        self.assertEqual(struct.unpack_from('<I', got, 0x618)[0], LAY.pool[3] - 0x70000)
        for bad in ('0x70001', '0x0', '0x180000'):
            self.refused('size', {'do': 'memory', 'size': bad})

    def test_blob(self):
        with tempfile.TemporaryDirectory() as t:
            Path(t, 'x.bin').write_bytes(noise('blob', 5001)); Path(t, 'x.nm').write_text('10190101 T hello\n         U other\n')
            blob = {'do': 'blob', 'at': '0x10190000', 'file': 'x.bin', 'symbols': 'x.nm'}
            self.refused('free space', blob, folder=t)                            # the languages are still there
            img, new = build({'do': 'languages'}, blob, {'do': 'words', 'at': '0x10020000', 'new': ['hello+1']}, folder=t)
            self.assertEqual(new[0x190000:0x190000 + 5001], noise('blob', 5001))
            self.assertEqual(struct.unpack_from('<I', new, 0x20000)[0], 0x10190102)
            _, new = build(dict(blob, at='0x903C9000'), folder=t)                 # the free flash
            self.assertEqual(new[0x3C9000:0x3C9000 + 5001], noise('blob', 5001))
            self.refused('free space', dict(blob, at='0x903D4000'), folder=t)

    def test_command_line(self):
        with tempfile.TemporaryDirectory() as t:
            t = Path(t); fw, ch, out, back = t / 'fw.bin', t / 'c.json', t / 'o' / 'new.bin', t / 'back.bin'
            fw.write_bytes(OLD); ch.write_text(json.dumps([{'do': 'bytes', 'at': '0x10020000', 'new': '55aa'}]))
            run = lambda *a: patch.main([str(x) for x in a], LAY)
            with contextlib.redirect_stdout(io.StringIO()) as s:
                self.assertEqual(run('check', fw), 0); self.assertEqual(run('show', fw, ch), 0); self.assertFalse(out.exists())
                self.assertEqual(run('build', fw, ch, '-o', out), 0); self.assertEqual(run('undo', fw, out, '-o', back), 0)
                self.assertEqual(run('build', fw, ch), 1)
            self.assertIn('1 pieces', s.getvalue()); self.assertEqual(back.read_bytes(), OLD)
            new = out.read_bytes()                                                # restore reads the first word of this file
            self.assertEqual((t / 'o' / 'new.bin.sha256').read_text().split()[0], hashlib.sha256(new).hexdigest())
            self.assertEqual([p['at'] for p in json.loads((t / 'o' / 'new.bin.json').read_text())['pieces']], ['0x020000'])
            with contextlib.redirect_stdout(io.StringIO()), self.assertRaises(Refused): run('build', fw, ch, '-o', patch.PROJECT / 'owl_watch' / 'x.bin')
            broken = bytearray(new); broken[0x3E0000] ^= 1; out.write_bytes(broken)
            with self.assertRaises(Refused): run('undo', fw, out, '-o', back)


@unittest.skipUnless(os.environ.get('STOCK_FW'), 'STOCK_FW is not set')
class RealBackup(unittest.TestCase):
    def setUp(self):
        self.old = Path(os.environ['STOCK_FW']).read_bytes()

    def test_all_code_packs_the_same(self):
        p = Image(self.old).packed
        for i in range(p.count):
            data, first = p.pack(i, p.unpack(i)); a, n = p.entry(i)
            self.assertEqual((self.old[a:a + len(data)], n, p.room(i)), (data, first, len(data)))

    def test_first_experiment_is_one_piece(self):
        img = Image(self.old)
        img.step({'do': 'text', 'at': '0x101D375B', 'old': 'JH_Y36_A23', 'new': 'OWL_WATCH_'})
        new = img.finish()
        self.assertEqual(img.pieces, [0x1D3000]); self.assertEqual(sum(a != b for a, b in zip(self.old, new)), 10)

    def test_languages_and_memory(self):
        img = Image(self.old)
        for s in ('languages', 'memory'): img.step({'do': s, 'size': '0x70000'})
        img.finish()
        self.assertGreater(img.space[0][1] - img.space[0][0], 160 * 1024)
        self.assertEqual(img.space[0][1], 0x1B37F8)                               # a font begins at 0x1B37FB

    def test_games(self):
        img = Image(self.old)
        for s in ('games', 'languages', 'memory'): img.step({'do': s, 'size': '0x7F000'})
        new = img.finish()
        self.assertEqual(img.space, [(0x1868D0, 0x1B37F8), (0xFACDC, 0x10C97C), (0x15CC38, 0x16177C), LAY.free])
        self.assertEqual(new[0x10DCE0:0x10DCE0 + 4 * LAY.pictures[2]], self.old[0x10DCE0:0x10DCE0 + 4 * LAY.pictures[2]])         # all other pictures lie where they were


if __name__ == '__main__':
    unittest.main()
