#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks that an image does not contain the unwanted functions of the original any more. Only reads. build.sh runs it on every image.

  python3 check_safe.py IMAGE...

Why: on 25 December 2026 all images up to mvp5 still had the server functions, because the step was missing in the lists.
Checked is the code as the processor sees it, so also the packed part. This does not replace a test with a SIM card."""
import sys
from pathlib import Path
from patch import FLASH, Layout, Packed

WANTED = ((0x102E2F2A, 'c0460020', 'acts on certain messages by itself'),
          (0x100C2B54, '0020c0437047', 'opens a connection to a server'),
          (0x100C2B88, '0020c0437047', 'asks for the address of a server'),
          (0x10415A70, '10b5f3200121002262f738fe10bd', 'SOS dials 112 by itself'),
          (0x1039C834, b'http://0.0.0.0/'.ljust(40, b'\0').hex(), 'address of the first server'),
          (0x103D9CA8, b'http://0.0.0.0/'.ljust(29, b'\0').hex(), 'address of the second server'))


def read(flash, addr, n, lay=Layout()):
    if addr < lay.packed_run:
        return flash[addr - FLASH:addr - FLASH + n]
    packed, p = Packed(flash, lay), addr - lay.packed_run
    k = packed.pair
    out = b''.join(packed.unpack(i) for i in range(p // k, (p + n - 1) // k + 1))
    return out[p % k:p % k + n]


def main(files):
    bad = 0
    for f in files:
        flash = Path(f).read_bytes()
        for addr, new, what in WANTED:
            ok = read(flash, addr, len(new) // 2) == bytes.fromhex(new)
            bad += not ok
            print(f'{"good  switched off" if ok else "BAD   STILL ACTIVE"}: {what} ({addr:#x}, {Path(f).name})')
    return 1 if bad or not files else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
