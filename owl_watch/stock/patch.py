#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Builds a changed image of the original software from the owner's own backup. Never touches a watch.

  python3 patch.py check BACKUP                       is this exactly the version the addresses belong to?
  python3 patch.py show  BACKUP CHANGES...            prints every change and every 4 KB piece, writes nothing
  python3 patch.py build BACKUP CHANGES... -o OUT     writes OUT, OUT.sha256 (for linux/restore) and OUT.json (list of pieces)
  python3 patch.py undo  BACKUP IMAGE -o OUT          proves that IMAGE differs only in allowed places, writes the original again

CHANGES are JSON files, each a list of steps. Addresses are run addresses, as in the sym_*.h files. From 0x1022A000 up they mean
the packed (ALICE) code, which is unpacked, changed and packed again. 0x903C9000 to 0x903D4FFF is the free flash.

  {"do": "bytes", "at": "0x..", "old": "hex", "new": "hex"}         also "text" (old and new are texts, zeros fill up the rest)
  {"do": "words", "at": "0x..", "old": ["0x.."], "new": ["0x.."]}   32 bit numbers
  {"do": "jump",  "at": "0x..", "to": "0x.."}                       a function is replaced: its first 12 (or 14) bytes jump to "to"
  {"do": "call",  "at": "0x..", "old": "0x..", "to": "0x.."}        one BL goes to another function
  {"do": "games"}                                                   frees the sounds and pictures that only the games of the original use.
                                                                    Before "languages", then the room of both lies in one piece
  {"do": "languages"}                                               frees the texts of all languages except English and German
  {"do": "memory", "size": "0x70000"}                               takes RAM away from the pool of the original, fixed address
  {"do": "blob",  "at": "0x..", "file": "x.bin", "symbols": "x.nm"} our code or data in free space

"x.nm" is the output of arm-none-eabi-nm. Its names can stand for numbers. In "words" the address of a function is "name+1" (Thumb).

"old" is what must be there before (may be left out). "why" is a free text. Paths are relative to the JSON file.

Refused: another version of the software, anything below 0xA5B0 (bootloaders and the header they read), anything from 0x3D5000 (file
system with IMEI and radio calibration), changes that overlap, code outside of free space, output inside the project.

How the packed code is stored was learned from mtk_fw_tools by Donn Morrison (GPL 3), see tools/re/README.md. New here: each number
in the map is the place of 128 bytes of code (26 bits) and the packed length of the first 64 of them minus 13 (6 bits). So a changed
part that does not fit in its old place can move to any free place."""
import hashlib, json, lzma, os, struct, sys
from dataclasses import dataclass, field
from pathlib import Path

FLASH, RAW, PIECE = 0x10000000, 0x90000000, 0x1000
PROJECT = Path(__file__).resolve().parents[2]


class Refused(Exception):
    pass


@dataclass(frozen=True)
class Layout:
    """Facts about one version of the original software. The defaults are the A23, 11CW1352MP Y36A23TPCAMGAME, 14 August 2025."""
    size: int = 0x400000
    low: int = 0xA5B0                                   # below: bootloaders and the header they read
    high: int = 0x3D5000                                # from here: file system
    prints: tuple = (                                   # parts without personal data. They should be the same on every watch with this version
        (0x000000, 0x00A000, 'a9b24f070964d702bc025ca8aa67009d069d96a2818cd75fcb1db87aa93cdb7b'),
        (0x00A000, 0x1DD9E0, 'ba0c506c79f712397d2bc58c260622bb8ed746abb429d7323f59524423f5c571'),
        (0x1DDDE0, 0x3C8F2C, 'abe18bdc88e5c78db44f6d3ce72a6ccffefbadc1693d2547feb7da7277ace91e'),
        (0x3C8F2C, 0x3D5000, '8214a51c2d6a7bb5f9602ef9fcd8aae194cc658e1c2fdc0b686a0493e4a20675'))
    packed_head: int = 0x20C090                         # text ALICE_2
    packed_run: int = 0x1022A000                        # where the unpacked code appears
    free: tuple = (0x3C9000, 0x3D5000)                  # never used by the original. Only readable at 0x90000000 + place
    texts: int = 0x116590                               # table of the languages, 0x30 bytes each
    text_count: int = 22
    text_keep: tuple = (0, 8)                           # English, German
    text_menu: int = 0x1D6070                           # start value of the list "show in the menu", one byte each
    sounds: tuple = (0x10C97C, 4, 14, 0xFACD4)          # table of the sounds, first and end number of those of the games, a sound without data
    pictures: tuple = (0x10DCE0, 1143, 1093, 1143, 0x161788)            # the same for the pictures: table, all, first and end of the games, one without points
    picture_keep: tuple = (1119,)                       # 10 x 10 points, number 0x8EC3: the background of other windows too (0x1033D8C4)
    groups: tuple = (0x10DB78, 89)                      # small pictures are packed together, this table says where
    pool: tuple = (0x1022A610, 0xF01A2B40, 0x1022A618, 0x20DDAC)        # place and value of start and length of the memory pool


def number(x, names=None):
    if isinstance(x, int):
        return x
    name, _, more = x.partition('+') if isinstance(x, str) else (x, '', '')
    if names and name in names:
        return names[name] + int(more or '0', 0)
    try:
        return int(x, 0)
    except (ValueError, TypeError):
        raise Refused(f'{x!r} is neither a number nor a known name')


# ---------- Thumb code ----------

def bl(at, to):
    """the two halves of a BL. Reaches 4 MB in both directions"""
    d = (to & ~1) - at - 4
    if d & 1 or not -0x400000 <= d < 0x400000:
        raise Refused(f'a call from {at:#x} does not reach {to:#x}')
    return struct.pack('<HH', 0xF000 | d >> 12 & 0x7FF, 0xF800 | d >> 1 & 0x7FF)


def bl_target(at, b):
    hi, lo = struct.unpack('<HH', b)
    if hi >> 11 != 0x1E or lo >> 11 != 0x1F:
        return None
    d = (hi & 0x7FF) << 12 | (lo & 0x7FF) << 1
    return at + 4 + (d - 0x800000 if d & 0x400000 else d)


def jump(at, to):
    """a jump to any address that changes no register: push {r0, r1}, ldr r0, str r0 [sp, 4], pop {r0, pc}, address"""
    code = struct.pack('<4HI', 0xB403, 0x4801, 0x9001, 0xBD01, to | 1)
    return code if at % 4 == 0 else b'\xC0\x46' + code          # the address must lie at a multiple of 4: one empty step first


# ---------- the packed code ----------

class Packed:
    """ALICE: 64 bytes of code become a chain of bits. 3 bits say which group a word belongs to, then its number in this group of the
    dictionary, or in group 7 the 16 bits themselves. Each number of the map leads to two such blocks."""

    def __init__(s, flash, lay):
        s.flash, s.run = flash, lay.packed_run
        if flash[lay.packed_head:lay.packed_head + 8] != b'ALICE_2\0':
            raise Refused('no packed code at the expected place')
        s.first, s.map, words = (x - FLASH for x in struct.unpack_from('<3I', flash, lay.packed_head + 8))
        s.width = list(struct.unpack_from('<7H', flash, lay.packed_head + 20)) + [16]
        s.block = struct.unpack_from('<H', flash, lay.packed_head + 36)[0]
        s.start = [0]
        for w in s.width[:7]:
            s.start.append(s.start[-1] + (1 << w))
        s.count = (words - s.map) // 4 - 1                      # the last number of the map only marks the end
        s.words, s.end = struct.unpack_from(f'<{s.start[7]}H', flash, words), words + 2 * s.start[7]
        s.where = {}
        for g in range(7):
            for i in range(1 << s.width[g]):
                s.where.setdefault(s.words[s.start[g] + i], (g, i))
        s.pair = 2 * s.block

    def entry(s, i, flash=None):
        v = struct.unpack_from('<I', flash or s.flash, s.map + 4 * i)[0]
        return v & 0x3FFFFFF, (v >> 26) + 13

    def room(s, i):
        return s.entry(i + 1)[0] - s.entry(i)[0]

    def _branches(s, code, off, sign):
        """the packer stores calls counted from the start of the code. A call across two blocks is left alone"""
        out, p = bytearray(code), 0
        while p < len(code) - 2:
            hi, lo = struct.unpack_from('<HH', code, p)
            if hi >> 11 == 0x1E and lo >> 11 in (0x1F, 0x1D):
                v = ((hi & 0x7FF) << 12 | (lo & 0x7FF) << 1) + sign * (off + p + 2) & 0x7FFFFF
                struct.pack_into('<HH', out, p, 0xF000 | v >> 12, lo & 0xF800 | v >> 1 & 0x7FF)
                p += 4
            else:
                p += 2
        return bytes(out)

    def unpack(s, i, flash=None):
        """the 128 bytes of pair i as the processor sees them"""
        flash = flash or s.flash
        at, first = s.entry(i, flash)
        out = b''
        for n, a in enumerate((at, at + first)):
            bits, pos, res = int.from_bytes(flash[a:a + 80].ljust(80, b'\0'), 'big'), 640, []
            for _ in range(s.block // 2):
                g = bits >> pos - 3 & 7
                w = s.width[g]
                pos -= 3 + w
                v = bits >> pos & (1 << w) - 1
                res.append(v if g == 7 else s.words[s.start[g] + v])
            out += s._branches(struct.pack(f'<{len(res)}H', *res), i * s.pair + n * s.block, -1)
        return out

    def pack(s, i, code):
        """packed bytes of pair i, and the length of the first half"""
        parts = []
        for n in (0, 1):
            off = n * s.block
            half = s._branches(code[off:off + s.block], i * s.pair + off, 1)
            bits = length = 0
            for x in struct.unpack(f'<{s.block // 2}H', half):
                g, v = s.where.get(x, (7, x))
                w = s.width[g]
                bits, length = bits << 3 + w | g << w | v, length + 3 + w
            size = (length + 7) // 8
            parts.append((bits << size * 8 - length).to_bytes(size, 'big'))
        if not 13 <= len(parts[0]) <= 76:
            raise Refused('packed block with an impossible length')
        return b''.join(parts), len(parts[0])


# ---------- the image ----------

@dataclass
class Image:
    old: bytes
    lay: Layout = field(default_factory=Layout)

    def __post_init__(s):
        lay = s.lay
        if len(s.old) != lay.size:
            raise Refused(f'the backup has {len(s.old):#x} bytes, not {lay.size:#x}')
        for a, b, want in lay.prints:
            if hashlib.sha256(s.old[a:b]).hexdigest() != want:
                raise Refused(f'the backup is another version or damaged: {a:#08x} to {b:#08x} is not what the addresses belong to')
        s.new, s.claims, s.code, s.names, s.log = bytearray(s.old), [], {}, {}, []
        s.packed = Packed(s.old, lay)
        s.space = [lay.free]                                    # places nobody needs. Grows with "languages"

    # places
    def place(s, addr):
        """('flash', place) or ('code', offset in the unpacked code)"""
        if RAW <= addr < RAW + s.lay.size:
            return 'flash', addr - RAW
        if s.lay.packed_run <= addr < s.lay.packed_run + s.packed.count * s.packed.pair:
            return 'code', addr - s.lay.packed_run
        if FLASH <= addr < s.lay.packed_run:
            return 'flash', addr - FLASH
        raise Refused(f'{addr:#x} is not in the software')

    def read(s, addr, n, new=False):
        kind, p = s.place(addr)
        if kind == 'flash':
            return bytes((s.new if new else s.old)[p:p + n])
        k, out = s.packed.pair, b''
        for i in range(p // k, (p + n - 1) // k + 1):
            out += bytes(s.code[i]) if new and i in s.code else s.packed.unpack(i)
        return out[p % k:p % k + n]

    def _claim(s, kind, a, n, why):
        if kind == 'flash' and not s.lay.low <= a <= a + n <= s.lay.high:
            what = 'the file system with IMEI and calibration' if a + n > s.lay.high else 'the bootloaders or the header they read'
            raise Refused(f'{why}: {a:#x} to {a + n:#x} touches {what}')
        for k, x, y, w in s.claims:
            if k == kind and a < y and x < a + n:
                raise Refused(f'{why}: overlaps with "{w}" at {max(a, x):#x}')
        s.claims.append((kind, a, a + n, why))

    def write(s, addr, data, old=None, why=''):
        kind, p = s.place(addr)
        if not data:
            raise Refused(f'{why}: nothing to write')
        before = s.read(addr, len(data))
        if old is not None and before[:len(old)] != old:
            raise Refused(f'{why}: at {addr:#x} is not what was expected before the change')
        s._claim(kind, p, len(data), why)
        s.log.append((addr, before, bytes(data), why))
        if kind == 'flash':
            if s.lay.packed_head < p + len(data) and p < s.packed.end:
                raise Refused(f'{why}: {addr:#x} is packed code, use its run address')
            s.new[p:p + len(data)] = data
            return
        k = s.packed.pair
        for n, b in enumerate(data):
            i = (p + n) // k
            if i not in s.code:
                s.code[i] = bytearray(s.packed.unpack(i))
            s.code[i][(p + n) % k] = b

    # steps
    def step(s, c, folder=Path('.')):
        do, why = c.get('do'), c.get('why') or f'{c.get("do")} {c.get("at", "")}'.strip()
        get = lambda k: number(c[k], s.names)
        try:
            if do == 'bytes':
                s.write(get('at'), bytes.fromhex(c['new']), bytes.fromhex(c['old']) if 'old' in c else None, why)
            elif do == 'text':
                old, new = c['old'].encode('latin-1'), c['new'].encode('latin-1')
                if len(new) > len(old):
                    raise Refused(f'{why}: the new text is longer than the old one')
                s.write(get('at'), new.ljust(len(old), b'\0'), old, why)
            elif do == 'words':
                pack = lambda v: b''.join(struct.pack('<I', number(x, s.names) & 0xFFFFFFFF) for x in v)
                s.write(get('at'), pack(c['new']), pack(c['old']) if 'old' in c else None, why)
            elif do == 'jump':
                at = get('at') & ~1
                code = jump(at, get('to'))
                if any(x >> 8 == 0xB5 for x in struct.unpack(f'<{len(code) // 2 - 1}H', s.read(at + 2, len(code) - 2))):
                    raise Refused(f'{why}: another function begins inside of the {len(code)} bytes from {at:#x}')
                s.write(at, code, bytes.fromhex(c['old']) if 'old' in c else None, why)
            elif do == 'call':
                at = get('at')
                was = bl_target(at, s.read(at, 4))
                if was is None:
                    raise Refused(f'{why}: there is no BL at {at:#x}')
                if 'old' in c and was != get('old') & ~1:
                    raise Refused(f'{why}: the BL at {at:#x} goes to {was:#x}')
                s.write(at, bl(at, get('to')), None, why)
            elif do == 'games':
                s.games(why)
            elif do == 'languages':
                s.languages(why)
            elif do == 'memory':
                s.memory(get('size'), why)
            elif do == 'blob':
                s.blob(c, folder, why)
            else:
                raise Refused(f'unknown step {do!r}')
        except KeyError as e:
            raise Refused(f'{why}: {e} is missing')

    def games(s, why):
        """The sounds and pictures of the games get the entry of an empty one, so even a game that is started all the same finds nothing to read and nothing
        breaks. Their data becomes three free places. What the tables say is checked first: nothing else may lie in there."""
        lay, word = s.lay, lambda a: struct.unpack_from('<I', s.old, a)[0]

        def one_piece(places, others, what):
            """the places must follow each other without a gap, and no other entry of the table may lead into them. What comes behind may begin at any byte"""
            places = sorted(places); end = [a + b + 3 & ~3 for a, b in places]
            if any(b != a for b, (a, _) in zip(end, places[1:])) or any(places[0][0] <= a < end[-1] for a in others):
                raise Refused(f'the table of the {what} makes no sense')
            return places[0][0], sum(places[-1]) & ~3

        table, first, end, empty = lay.sounds
        at = [word(table + 4 * i) - FLASH for i in range(end)]
        a, b = one_piece([(x, 8 + int.from_bytes(s.old[x + 1:x + 4], 'little')) for x in at[first:]], at[:first], 'sounds')
        s.write(FLASH + table + 4 * first, struct.pack('<I', FLASH + empty) * (end - first), None, why + ': sounds')
        free = [(a, b)]

        table, count, first, end, empty = lay.pictures
        entry = [word(table + 4 * i) for i in range(count)]     # a place, or 0xB0000000 + 64 * group + 2 * number in the group + 1
        own = range(first, end)
        group = [word(lay.groups[0] + 4 * i) - FLASH for i in range(lay.groups[1])]
        ours = {entry[i] >> 6 & 0x3FF for i in own if entry[i] >> 28 == 0xB} - {e >> 6 & 0x3FF for i, e in enumerate(entry) if e >> 28 == 0xB and i not in own}
        raw = [(entry[i] - FLASH, 8 + int.from_bytes(s.old[entry[i] - FLASH + 2:entry[i] - FLASH + 5], 'little')) for i in own if entry[i] >> 28 != 0xB and entry[i] != FLASH + empty]
        a, b = one_piece([(group[g], 4 + int.from_bytes(s.old[group[g] + 2:group[g] + 4], 'big')) for g in ours], [x for g, x in enumerate(group) if g not in ours], 'packed pictures')
        new, kept = [FLASH + empty] * len(own), b''
        for i in lay.picture_keep:                              # stays as it is, but no longer packed
            data = s.packed_pictures(group[entry[i] >> 6 & 0x3FF])[(entry[i] & 0x3F) >> 1]
            new[i - first] = FLASH + a + len(kept); kept += data + bytes(-len(data) % 4)
        s.write(FLASH + a, kept, None, why + ': picture that stays')
        free += [(a + len(kept), b), one_piece(raw, [e - FLASH for i, e in enumerate(entry) if e >> 28 != 0xB and i not in own], 'pictures')]
        s.write(FLASH + table + 4 * first, struct.pack(f'<{len(own)}I', *new), None, why + ': pictures')
        for g in sorted(ours):                                  # nothing asks for these groups any more. If something did, it would find a whole one
            s.write(FLASH + lay.groups[0] + 4 * g, struct.pack('<I', FLASH + group[min(ours) - 1]), None, why + ': groups of pictures')
        s.space = free + s.space

    def packed_pictures(s, at):
        """the pictures of one group: length unpacked and packed, then LZMA. Inside each has its length in front"""
        full, small = struct.unpack_from('>2H', s.old, at)
        b, out = lzma.LZMADecompressor(lzma.FORMAT_ALONE).decompress(s.old[at + 4:at + 4 + small], full), []
        while b:
            n = int.from_bytes(b[:4], 'big'); out.append(b[4:4 + n]); b = b[4 + n:]
        return out

    def languages(s, why):
        """All other languages get the entry of English, so a chosen one shows English and never reads a missing text. The packed texts
        that stay move together, the rest of their area becomes one free place. The menu ends with the last language that is kept:
        the original finds a language by its number, so nothing may move up. If the place in front is free (step "games"), the texts go there."""
        lay = s.lay
        table = [bytearray(s.old[lay.texts + 0x30 * i:lay.texts + 0x30 * (i + 1)]) for i in range(lay.text_count + 2)]      # the last two are common texts
        parts, last = {}, 0                                     # place of a packed text -> length, and whether it is still needed
        for i, e in enumerate(table):
            for at, size in ((0x18, 0x20), (0x24, 0x2C)):
                a, n = struct.unpack_from('<I', e, at)[0], struct.unpack_from('<I', e, size)[0]
                last = max(last, a - FLASH + n); n = n + 3 & ~3
                if a:
                    stays = i in lay.text_keep or i >= lay.text_count
                    parts[a - FLASH] = n, stays or parts.get(a - FLASH, (0, 0))[1]
        order = sorted(parts)
        if any(a + parts[a][0] != b for a, b in zip(order, order[1:])):
            raise Refused('the table of the languages makes no sense')
        first, end, new, moved = order[0], last & ~3, b'', {}         # the byte behind the last text is the first one of a font: do not round up
        before = [r for r in s.space if 0 <= first - r[1] <= 4]             # at most padding between them
        if before:
            first = before[0][0]; s.space.remove(before[0])
        for a in order:
            if parts[a][1]:
                moved[a + FLASH] = first + len(new) + FLASH
                new += s.old[a:a + parts[a][0]]
        for i, e in enumerate(table):
            if i < lay.text_count and i not in lay.text_keep:
                table[i] = bytearray(table[0])
                continue
            for at in (0x18, 0x24):
                a = struct.unpack_from('<I', e, at)[0]
                struct.pack_into('<I', e, at, moved.get(a, 0))
        s.write(FLASH + first, new, None, why + ': texts that stay')
        s.write(FLASH + lay.texts, b''.join(table), None, why + ': table')
        n = lay.text_count - max(lay.text_keep) - 1
        s.write(FLASH + lay.text_menu + max(lay.text_keep) + 1, bytes(n), b'\1' * n, why + ': menu')
        s.space = [(first + len(new), end)] + s.space

    def memory(s, size, why):
        """The pool has one start and one length, two small functions return them. The part in front of the new start is ours."""
        at, start, at2, length = s.lay.pool
        if size % PIECE or not 0 < size < length // 2:
            raise Refused(f'{why}: the size must be a multiple of {PIECE:#x} and below {length // 2:#x}')
        s.write(at, struct.pack('<I', start + size), struct.pack('<I', start), why)
        s.write(at2, struct.pack('<I', length - size), struct.pack('<I', length), why)
        s.names['OWL_RAM'], s.names['OWL_RAM_END'] = start, start + size

    def blob(s, c, folder, why):
        data = (folder / c['file']).read_bytes()
        data += b'\xFF' * (-len(data) % 4)
        kind, p = s.place(number(c['at'], s.names))
        if kind != 'flash' or p % 4 or not any(a <= p and p + len(data) <= b for a, b in s.space):
            raise Refused(f'{why}: {len(data)} bytes at {c["at"]} do not lie in free space. Free: ' + ', '.join(f'{a:#x} to {b:#x}' for a, b in s.space))
        s.write((FLASH if FLASH + p < s.lay.packed_run else RAW) + p, data, None, why)
        if 'symbols' in c:
            for line in (folder / c['symbols']).read_text().splitlines():
                f = line.split()
                if len(f) == 3 and f[1] in 'tTdDrRbB':
                    s.names[f[2]] = int(f[0], 16)

    def finish(s):
        """packs the changed code again and proves the result"""
        s.moved = []
        for i in sorted(s.code):
            data, first = s.packed.pack(i, bytes(s.code[i]))
            at, room = s.packed.entry(i)[0], s.packed.room(i)
            if len(data) > room:
                at = s.find(len(data))
                s.claims.append(('flash', at, at + len(data), 'moved code'))
            s.moved.append((i, room, len(data), at if len(data) > room else None))
            s.new[at:at + len(data)] = data
            struct.pack_into('<I', s.new, s.packed.map + 4 * i, first - 13 << 26 | at)
        new = bytes(s.new)
        for i in s.code:
            if s.packed.unpack(i, new) != bytes(s.code[i]):
                raise Refused('internal error: packed code does not unpack to the same')
        s.pieces = differences(s.old, new, s.lay)
        return new

    def find(s, n):
        """a free place for moved code, from the end of the smallest free space, so that the start stays for a blob"""
        for a, b in sorted(s.space, key=lambda r: (r[0] >= s.lay.free[0], r[1] - r[0])):
            at = b - n
            while at >= a:
                hit = [x for k, x, y, _ in s.claims if k == 'flash' and at < y and x < at + n]
                if not hit:
                    return at
                at = min(hit) - n
        raise Refused(f'no free place for {n} bytes of moved code. The step "languages" makes room')


def differences(old, new, lay):
    """the 4 KB pieces that differ. Refuses if anything else than the program area is touched"""
    out = [a for a in range(0, lay.size, PIECE) if old[a:a + PIECE] != new[a:a + PIECE]]
    if old[:lay.low] != new[:lay.low] or old[lay.high:] != new[lay.high:]:
        raise Refused('the image differs in the bootloaders or in the file system')
    return out


# ---------- command line ----------

def short(b):
    return b[:12].hex(' ') + (f' ... {len(b)} bytes' if len(b) > 12 else '')


def report(img):
    for addr, old, new, why in img.log:
        print(f'  {addr:#010x}  {why}\n      old  {short(old)}\n      new  {short(new)}')
    for i, room, need, at in img.moved:
        where = f'moved to {at:#x}' if at is not None else 'stays in its place'
        print(f'  packed code {img.lay.packed_run + i * img.packed.pair:#x}: had {room} bytes, needs {need}, {where}')
    print(f'{len(img.pieces)} pieces of 4 KB change: ' + ', '.join(f'0x{a:06x}' for a in img.pieces))
    free = []
    for a, b in img.space:
        for x, y in sorted((x, y) for k, x, y, _ in img.claims if k == 'flash' and x < b and a < y):
            free.append((a, x)); a = max(a, y)
        free.append((a, b))
    print('Free space left: ' + ', '.join(f'{a:#x} to {b:#x} ({(b - a) / 1024:.1f} KB)' for a, b in free if b - a >= 64))


def outside(path):
    p = Path(path).expanduser().resolve()
    if PROJECT in p.parents and PROJECT / 'backup' not in p.parents:
        raise Refused(f'{p} is inside the project. An image holds code of the vendor and the IMEI, it must stay outside')
    return p


def save(path, data):
    p = outside(path)
    p.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
    for q, b in ((p, data), (p.with_name(p.name + '.sha256'), f'{hashlib.sha256(data).hexdigest()}  {p.name}\n'.encode())):
        with open(os.open(q, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), 'wb') as f:
            f.write(b)
    return p


def main(a, lay=Layout()):
    out = None
    if '-o' in a[:-1]:
        i = a.index('-o'); out = a[i + 1]; a = a[:i] + a[i + 2:]
    if len(a) < 2 or a[0] not in ('check', 'show', 'build', 'undo') or (a[0] in ('build', 'undo')) != bool(out) or (a[0] == 'check') != (len(a) == 2):
        print(__doc__); return 1
    old = Path(a[1]).read_bytes()
    img = Image(old, lay)
    if a[0] == 'check':
        print('This is the known version.'); return 0
    if a[0] == 'undo':
        pieces = differences(old, Path(a[2]).read_bytes(), lay)
        p = save(out, old)
        print(f'{len(pieces)} pieces were changed: ' + ', '.join(f'0x{x:06x}' for x in pieces))
        print(f'{p} is the original again. On the watch:\n  sudo ./linux/restore --write --backup {p}')
        return 0
    for name in a[2:]:
        try:
            steps = json.loads(Path(name).read_text())
        except ValueError as e:
            raise Refused(f'{name}: {e}')
        for c in steps:
            img.step(c, Path(name).parent)
    new = img.finish()
    report(img)
    if a[0] == 'show':
        print('Nothing was written.'); return 0
    p = save(out, new)
    h = lambda b: hashlib.sha256(b).hexdigest()
    pieces = [{'at': f'0x{x:06x}', 'old': h(old[x:x + PIECE]), 'new': h(new[x:x + PIECE])} for x in img.pieces]
    p.with_name(p.name + '.json').write_text(json.dumps({'image': h(new), 'pieces': pieces, 'names': {k: hex(v) for k, v in img.names.items()}}, indent=1) + '\n')
    print(f'Written: {p}\nWrite it to the watch (only pieces that differ, it asks first):\n  sudo ./linux/restore --write --backup {p}\n'
          'Undo:\n  sudo ./linux/restore --write')
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main(sys.argv[1:]))
    except (Refused, OSError) as e:
        sys.exit(f'Refused: {e}')
