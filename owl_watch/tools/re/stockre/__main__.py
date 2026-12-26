# SPDX-License-Identifier: GPL-3.0-or-later
import argparse
import sys

from .code import Xrefs, disassemble, find_word, function_start
from .emulate import Emulator, record_panel
from .firmware import Firmware, FirmwareError, private_dir


def number(text):
    return int(text, 0)


def pair(text):
    a, _, b = text.partition('=')
    return int(a, 0), int(b or '0', 0)


def memory(text):
    a, _, b = text.partition('=')
    return int(a, 0), bytes.fromhex(b)


def span(text):
    """ADDR:LEN, both hexadecimal, 0x is optional."""
    a, _, n = text.partition(':')
    return int(a, 16), int(n or '40', 16)


def show(where, value=None):
    return hex(where) if isinstance(where, int) else where


def main(argv=None):
    p = argparse.ArgumentParser(prog='stockre', description='Read the stock firmware of an MT6261 watch.')
    p.add_argument('firmware', help='your own flash backup, only read')
    p.add_argument('--cache', metavar='DIR', help='keep unpacked code here, outside of the project (without: nothing is kept)')
    sub = p.add_subparsers(dest='cmd', required=True)
    sub.add_parser('info', help='what is in the file')
    c = sub.add_parser('dis', help='disassemble'); c.add_argument('span', nargs='+', type=span, metavar='ADDR:LEN')
    c.add_argument('--block', type=int, metavar='N', help='inside block N instead (see blocks)')
    c = sub.add_parser('calls', help='who calls these addresses'); c.add_argument('addr', nargs='+', type=number)
    c = sub.add_parser('lits', help='who loads these numbers, for example register addresses'); c.add_argument('value', nargs='+', type=number)
    c = sub.add_parser('find', help='where these numbers lie in the raw flash'); c.add_argument('value', nargs='+', type=number)
    sub.add_parser('blocks', help='list the blocks that are unpacked into RAM')
    c = sub.add_parser('unpack', help='write all unpacked code into a folder'); c.add_argument('dir')
    c = sub.add_parser('run', help='run a function and show its register writes')
    c.add_argument('addr', type=number); c.add_argument('arg', nargs='*', type=number)
    c.add_argument('--read', action='append', default=[], type=pair, metavar='REG=VALUE', help='what reading this register gives')
    c.add_argument('--stub', action='append', default=[], type=pair, metavar='ADDR=VALUE', help='skip this function, it returns VALUE')
    c.add_argument('--ram', action='append', default=[], type=memory, metavar='ADDR=HEX', help='put these bytes into RAM first')
    c = sub.add_parser('panel', help='run screen functions and show commands and data'); c.add_argument('addr', nargs='+', type=number)
    a = p.parse_args(argv)

    fw = Firmware(a.firmware, a.cache)
    if a.cmd == 'info':
        print(f'sha256       {fw.sha}\nflash        {len(fw.flash):#x} bytes\nplain code   {fw.code_ranges[0][0]:#x} to {fw.code_ranges[0][1]:#x}')
        print(f'ALICE code   {fw.alice_base:#x} to {fw.code_ranges[1][1]:#x}, branch shift {fw.alice_shift}\nblocks       {len(fw.blocks())}')
    elif a.cmd == 'dis':
        code = fw.image
        if a.block is not None:
            blocks = fw.blocks()
            if not 0 <= a.block < len(blocks):
                p.error(f'there are blocks 0 to {len(blocks) - 1}')
            code = blocks[a.block].code
        for start, length in a.span:
            if not code.base <= start < code.base + len(code.data):
                p.error(f'{start:#x} is outside of this code')
            print('-----', f'{start:x}')
            print('\n'.join(disassemble(code, start, length)))
    elif a.cmd in ('calls', 'lits'):
        x = Xrefs(fw)
        for v in getattr(a, 'addr' if a.cmd == 'calls' else 'value'):
            places = x.calls.get(v & ~1, []) if a.cmd == 'calls' else x.lits.get(v, []) + x.adrs.get(v, [])
            print(hex(v), 'nobody' if not places else '')
            for at in places:
                print(f'  {at:#x} in the function at {function_start(fw.image, at):#x}')
    elif a.cmd == 'find':
        for v in a.value:
            print(hex(v), *map(hex, find_word(fw, v)))
    elif a.cmd == 'blocks':
        for b in fw.blocks():
            print(f'{b.index:2} {b.ident} runs at {b.run_addr:#x}, {len(b.code.data):#x} bytes')
    elif a.cmd == 'unpack':
        d = private_dir(a.dir)
        (d / f'alice_{fw.alice_base:08x}.bin').write_bytes(fw.alice)
        for b in fw.blocks():
            (d / f'block_{b.index:02}_{b.run_addr:08x}.bin').write_bytes(b.code.data)
        print('written to', d, '(vendor code, keep it private)')
    elif a.cmd == 'run':
        emu = Emulator(fw, {addr: lambda e, r, v=v: v for addr, v in a.stub}, dict(a.read), dict(a.ram))
        try:
            result = f'returns {emu.call(a.addr, *a.arg):#x}'
        except RuntimeError as e:
            result = f'stopped: {e}'
        for where, size, value in emu.log:
            print(f'  {show(where)} {"<-" if size else ""} {value:#x}' + (f'  ({size * 8} bit)' if size else ''))
        print(result)
    elif a.cmd == 'panel':
        for addr in a.addr:
            print('=====', hex(addr))
            steps, error = record_panel(fw, addr)
            for s in steps:
                print(' ', ' '.join(f'{v:02x}' if isinstance(v, int) else v for v in s) if isinstance(s, list) else s)
            if error:
                print('  stopped:', error)


if __name__ == '__main__':
    try:
        main()
    except (FirmwareError, OSError) as e:
        sys.exit(f'stockre: {e}')
