# SPDX-License-Identifier: GPL-3.0-or-later
"""Load a flash backup and unpack its packed code.

Three kinds of code are in the flash of a MAUI 11C device:
  plain   runs where it lies, flash is mapped at 0x10000000
  ALICE   packed Thumb code. The chip unpacks it piece by piece at run time and shows it at another address
  blocks  LZMA packed pieces (header text "DCMGBODY") that the firmware copies into RAM, among them the driver start

The ALICE layout (header fields, 3 bit length prefix, dictionary, map of the pieces, changed branch targets) was learned from
mtk_fw_tools by Donn Morrison, https://github.com/donnm/mtk_fw_tools, GPL 3 or later."""
import hashlib
import json
import lzma
import os
import struct
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

FLASH = 0x10000000
PROJECT = Path(__file__).resolve().parents[3]


class FirmwareError(Exception):
    pass


@dataclass(frozen=True)
class Layout:
    """Addresses that differ from firmware to firmware. The defaults are the A23 (board Y36 / T47 V6.0)."""
    code_start: int = 0x1000A000            # plain code of the main program, end not included
    code_end: int = 0x101DD000
    ram_init: tuple = (0x101D26E8, 0xF0088FC0, 0x9468)      # start values of the RAM: place in flash, place in RAM, length


def private_dir(path):
    """A folder for unpacked vendor code. Never inside the project, so that it cannot be published by accident."""
    path = Path(path).expanduser().resolve()
    if path == PROJECT or PROJECT in path.parents:
        raise FirmwareError(f"{path} is inside the project. Unpacked vendor code must stay outside of it")
    path.mkdir(parents=True, exist_ok=True, mode=0o700)
    return path


def branch_field(buf, pos):
    """The 23 bit number of a two part Thumb branch at pos, and whether it switches to ARM code (BLX). None if there is none."""
    hi, lo = struct.unpack_from('<HH', buf, pos)
    if hi >> 11 != 0x1E or lo >> 11 not in (0x1F, 0x1D):
        return None
    return (hi & 0x7FF) << 12 | (lo & 0x7FF) << 1, lo >> 11 == 0x1D


class Code:
    """A piece of Thumb code. absolute: branches hold the place inside the piece instead of the distance (the LZMA blocks)."""

    def __init__(self, data, base, absolute=False):
        self.data, self.base, self.absolute = bytes(data), base, absolute

    def target(self, addr):
        """Where the branch with link at addr goes, or None."""
        pos = addr - self.base
        if pos < 0 or pos + 4 > len(self.data):
            return None
        field = branch_field(self.data, pos)
        if field is None:
            return None
        value, to_arm = field
        if value & 0x400000:
            value -= 0x800000
        t = self.base + value if self.absolute else addr + 4 + value
        return t & ~3 if to_arm else t

    def word(self, addr):
        return struct.unpack_from('<I', self.data, addr - self.base)[0]

    def half(self, addr):
        return struct.unpack_from('<H', self.data, addr - self.base)[0]


@dataclass(frozen=True)
class Block:
    index: int
    ident: str
    run_addr: int
    code: Code


class Firmware:
    def __init__(self, path, cache=None, layout=Layout()):
        self.flash = Path(path).read_bytes()
        self.layout = layout
        self.sha = hashlib.sha256(self.flash).hexdigest()
        self._cache = private_dir(cache) if cache else None
        key = hashlib.sha256((self.sha + repr(layout) + Path(__file__).read_text()).encode()).hexdigest()[:16]
        self._key = key
        self.plain = Code(self.flash, FLASH)
        meta, alice = self._load('alice.json'), self._load('alice.bin')
        if meta is None or alice is None:
            self.alice_raw = self._unpack_alice()
            self.alice_base = self._find_alice_base(self.alice_raw)
            self.alice_shift, fixed = self._fix_branches(self.alice_raw)
            self._save('alice.json', json.dumps({'base': self.alice_base, 'shift': self.alice_shift}).encode())
            self._save('alice.bin', fixed)
        else:
            meta = json.loads(meta)
            self.alice_base, self.alice_shift, fixed, self.alice_raw = meta['base'], meta['shift'], alice, None
        self.alice = fixed
        gap = self.alice_base - FLASH           # what the program sees: flash, and from alice_base on the unpacked code
        self.image = Code(self.flash[:gap].ljust(gap, b'\0') + fixed, FLASH)
        self.code_ranges = [(layout.code_start, layout.code_end), (self.alice_base, self.alice_base + len(fixed))]

    # ---------- cache ----------
    def _load(self, name):
        p = self._cache and self._cache / f'{self._key}_{name}'
        return p.read_bytes() if p and p.exists() else None

    def _save(self, name, data):
        if self._cache:
            p = self._cache / f'{self._key}_{name}'
            tmp = p.with_suffix('.tmp')
            tmp.write_bytes(data)
            os.replace(tmp, p)

    # ---------- ALICE ----------
    def _unpack_alice(self):
        head = self.flash.find(b'ALICE_2\0')
        if head < 0:
            raise FirmwareError('no ALICE_2 part found (ALICE_1 is not supported)')
        base, map_addr, dict_addr = struct.unpack_from('<III', self.flash, head + 8)
        widths = list(struct.unpack_from('<7H', self.flash, head + 20)) + [16]
        block_size = struct.unpack_from('<H', self.flash, head + 36)[0]
        if not FLASH <= base < map_addr < dict_addr < FLASH + len(self.flash) or block_size not in (32, 64, 128) or max(widths) > 16:
            raise FirmwareError('the ALICE header makes no sense')
        first = [0]                             # number of the first dictionary entry of each group
        for w in widths[:7]:
            first.append(first[-1] + (1 << w))
        count = min(first[7], (FLASH + len(self.flash) - dict_addr) // 2)
        words = struct.unpack_from(f'<{count}H', self.flash, dict_addr - FLASH)
        pieces = struct.unpack_from(f'<{(dict_addr - map_addr) // 4}I', self.flash, map_addr - FLASH)
        out = []
        for entry in pieces:                    # each entry points to two blocks. Its top byte is not part of the address
            start = entry & 0xFFFFFF | base & 0xFF000000
            if not base <= start < map_addr:
                break
            chunk = self.flash[start - FLASH:start - FLASH + 5 * block_size]       # longer than two blocks can ever be
            bits, total, pos = int.from_bytes(chunk, 'big'), len(chunk) * 8, 0
            for _ in range(2):
                for _ in range(block_size // 2):
                    group = bits >> total - pos - 3 & 7
                    w = widths[group]
                    value = bits >> total - pos - 3 - w & (1 << w) - 1
                    pos += 3 + w
                    out.append(value if group == 7 else words[first[group] + value])       # group 7: not packed
                pos = pos + 7 & ~7              # the next block starts at a whole byte
        self.block_size = block_size
        return struct.pack(f'<{len(out)}H', *out)

    def _find_alice_base(self, raw):
        """The address where the unpacked code appears. Plain code calls into it, and nearly every function starts with a push:
        the distance that lets the most calls end on a push is the right one."""
        a, b = self.layout.code_start, self.layout.code_end
        targets = {t for addr in range(a, b - 4, 2) if (t := self.plain.target(addr)) and b + 0x10000 <= t < FLASH + 0x800000}
        pushes = [p for p in range(0, len(raw), 2) if raw[p + 1] == 0xB5]
        by_low = {}
        for p in pushes:                        # the address is a multiple of 4096, so only equal low bits can match
            by_low.setdefault(p & 0xFFF, []).append(p)
        votes = Counter(t - p for t in sorted(targets)[:4000] for p in by_low.get(t & 0xFFF, ()))
        if not votes:
            raise FirmwareError('no calls into the packed code found, check Layout')
        return votes.most_common(1)[0][0]

    def _fix_branches(self, raw):
        """The packer stored branch targets counted from the start of the code. Turn them back into distances."""
        def fixed(shift):
            out, pos = bytearray(raw), 0
            while pos < len(out) - 3:
                if pos % self.block_size == self.block_size - 2:            # a branch across two blocks was left alone
                    pos += 2
                    continue
                field = branch_field(raw, pos)
                if field is None:
                    pos += 2
                    continue
                dist = field[0] - pos - shift & 0x7FFFFF
                lo = struct.unpack_from('<H', raw, pos + 2)[0]
                struct.pack_into('<HH', out, pos, 0xF000 | dist >> 12, lo & 0xF800 | dist >> 1 & 0x7FF)
                pos += 4
            return bytes(out)

        def score(data):                        # share of calls that end on a push, in the first part of the code
            code, good, end = Code(data, self.alice_base), 0, self.alice_base + len(data)
            for addr in range(self.alice_base, self.alice_base + min(len(data) - 4, 400000), 2):
                t = code.target(addr)
                if t is None or (addr - self.alice_base) % self.block_size == self.block_size - 2:
                    continue
                if self.alice_base <= t < end - 2:
                    good += data[t - self.alice_base + 1] == 0xB5
                elif self.layout.code_start <= t < self.layout.code_end:
                    good += self.flash[t - FLASH + 1] == 0xB5
            return good

        return max(((k, fixed(k)) for k in (-4, -2, 0, 2, 4, 6)), key=lambda x: score(x[1]))

    # ---------- blocks that are unpacked into RAM ----------
    def blocks(self):
        """After the text come 0x88 bytes, the number of blocks and 20 bytes for each: name, address in RAM, length, packed
        length, place. At the place lie 12 bytes and then a normal LZMA file."""
        head = self.flash.find(b'DCMGBODY')
        if head < 0:
            return []
        out = []
        for i in range(struct.unpack_from('<I', self.flash, head + 0x88)[0]):
            ident, run, size, packed, place = struct.unpack_from('<4s4I', self.flash, head + 0x8C + 20 * i)
            start = head + place + 12
            try:
                data = lzma.LZMADecompressor(lzma.FORMAT_ALONE).decompress(self.flash[start:start + packed + 64], size)
            except lzma.LZMAError as e:
                raise FirmwareError(f'block {i} does not unpack: {e}') from e
            out.append(Block(i, ident.hex(), run, Code(data, run, absolute=True)))
        return out
