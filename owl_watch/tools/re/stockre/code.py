# SPDX-License-Identifier: GPL-3.0-or-later
"""Disassembler and cross references for Thumb code."""
import json
import struct

import capstone

_THUMB = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_THUMB)


def disassemble(code, addr, length):
    """One line per instruction. Values loaded from the code are shown behind ';='. The chip has only 16 bit Thumb plus the
    two part branch, so newer 32 bit instructions are never shown: what looks like one is data."""
    pc, end, out = addr & ~1, (addr & ~1) + length, []
    while pc < end:
        t = code.target(pc)
        if t is not None:
            line = f'{pc:08x} bl 0x{t:08x}'
            if code.absolute and 0 <= t - code.base <= len(code.data) - 8 and code.word(t) == 0xE51FF004:
                line += f' ;-> 0x{code.word(t + 4):08x}'         # a jump pad to code far away
            out.append(line)
            pc += 4
            continue
        raw = code.data[pc - code.base:pc - code.base + 2]
        if len(raw) < 2:
            break
        ins = next(_THUMB.disasm(raw, pc, 1), None)
        if ins is None:
            out.append(f'{pc:08x} .hw {raw[::-1].hex()}')
        else:
            line = f'{pc:08x} {ins.mnemonic} {ins.op_str}'
            if ins.mnemonic.startswith('ldr') and '[pc' in ins.op_str:
                at = (pc + 4 & ~3) + (raw[0]) * 4
                if at - code.base + 4 <= len(code.data):
                    line += f' ;=0x{code.word(at):08x}'
            out.append(line)
        pc += 2
    return out


def function_start(code, addr):
    """The nearest push before addr. A guess that is nearly always right."""
    addr &= ~1
    while addr > code.base and code.data[addr - code.base + 1] != 0xB5:
        addr -= 2
    return addr


class Xrefs:
    """calls: target -> places that call it. lits: number -> places that load it. adrs: address -> places that form it."""

    def __init__(self, fw):
        saved = fw._load('xrefs.json')
        if saved:
            self.calls, self.lits, self.adrs = ({int(k): v for k, v in part.items()} for part in json.loads(saved))
            return
        self.calls, self.lits, self.adrs = {}, {}, {}
        code, size = fw.image, len(fw.image.data)
        for start, end in fw.code_ranges:
            halves = struct.unpack_from(f'<{(end - start) // 2}H', code.data, start - code.base)
            for i, h in enumerate(halves[:-2]):
                kind = h >> 11
                if kind not in (0x1E, 9, 0x14):
                    continue
                addr = start + 2 * i
                if kind == 0x1E:
                    if t := code.target(addr):
                        self.calls.setdefault(t, []).append(addr)
                    continue
                at = (addr + 4 & ~3) + (h & 255) * 4
                if kind == 0x14:
                    self.adrs.setdefault(at, []).append(addr)
                elif at - code.base + 4 <= size:
                    self.lits.setdefault(code.word(at), []).append(addr)
        fw._save('xrefs.json', json.dumps([self.calls, self.lits, self.adrs]).encode())


def find_word(fw, value):
    """Every place in the raw flash that holds this number, at any alignment."""
    pat, pos, out = struct.pack('<I', value), -1, []
    while (pos := fw.flash.find(pat, pos + 1)) >= 0:
        out.append(fw.plain.base + pos)
    return out
