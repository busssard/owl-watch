# SPDX-License-Identifier: GPL-3.0-or-later
"""Run single stock functions on the PC and write down what they do to the registers. No watch is needed or touched.

Registers are not simulated: a write is logged and remembered, a read gives the last value written (0 at first), or what
`reads` says. A routine that waits for a register to change therefore needs an entry in `reads`.

Only the flash and the unpacked ALICE code can run. RAM is data: a jump there (an empty function pointer, or a helper in the
fast RAM of the chip that has no stub) ends the run with an error instead of silently doing nothing."""
import struct

import unicorn
from unicorn import arm_const as arm

from .firmware import FLASH

IO, IO_SIZE = 0xA0000000, 0x1000000
RAM, RAM_SIZE = 0xF0000000, 0x400000
CHIP_RAM, CHIP_RAM_SIZE = 0x70000000, 0x20000
STOP = 0x7FFF0000
_ARGS = (arm.UC_ARM_REG_R0, arm.UC_ARM_REG_R1, arm.UC_ARM_REG_R2, arm.UC_ARM_REG_R3)


def _switch8(emu, args):
    """Helper of the compiler: behind the call lies a table (count, then one byte for each case). Case number in r3."""
    lr, case = emu.uc.reg_read(arm.UC_ARM_REG_LR) | 1, args[3]
    count = emu.uc.mem_read(lr - 1, 1)[0]
    step = emu.uc.mem_read(lr + min(case, count), 1)[0]
    emu.uc.reg_write(arm.UC_ARM_REG_LR, lr + 2 * step)
    return args[0]


def _wait(emu, args):
    emu.log.append(('wait', 0, args[0]))


# A23: routines that lie in the fast RAM of the chip and are not part of the flash image we map, and the delay in milliseconds
A23_STUBS = {0x1000B054: lambda e, a: 0, 0x1000B04C: lambda e, a: 0,        # interrupts off and on
             0x10073A8C: lambda e, a: 1,                                    # "are we inside an interrupt?" 1 avoids waiting
             0x10093B9C: _switch8, 0x10071A7C: _wait}


class Emulator:
    def __init__(self, fw, stubs=None, reads=None, ram=None):
        """stubs: address -> function(emulator, [r0..r3]) that replaces the routine there and returns r0.
        reads: register -> number or function() for reads. ram: address -> bytes to put there first."""
        self.stubs = {**A23_STUBS, **(stubs or {})}
        self.reads, self.regs, self.log = dict(reads or {}), {}, []
        uc = self.uc = unicorn.Uc(unicorn.UC_ARCH_ARM, unicorn.UC_MODE_THUMB)
        image = fw.image.data
        uc.mem_map(FLASH, len(image) + 0xFFF & ~0xFFF)
        uc.mem_write(FLASH, image)
        for start, size in ((RAM, RAM_SIZE), (CHIP_RAM, CHIP_RAM_SIZE), (0, 0x100000)):
            uc.mem_map(start, size, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
        uc.mem_map(STOP, 0x1000)
        src, dst, size = fw.layout.ram_init
        uc.mem_write(dst, fw.flash[src - FLASH:src - FLASH + size])
        for addr, data in (ram or {}).items():
            uc.mem_write(addr, data)
        uc.mmio_map(IO, IO_SIZE, self._read, None, self._write, None)
        uc.hook_add(unicorn.UC_HOOK_CODE, self._step)

    def _read(self, uc, offset, size, _):
        value = self.reads.get(IO + offset)
        if value is None:
            return self.regs.get(IO + offset, 0)
        return value() if callable(value) else value

    def _write(self, uc, offset, size, value, _):
        self.regs[IO + offset] = value
        self.log.append((IO + offset, size, value))

    def _step(self, uc, addr, size, _):
        stub = self.stubs.get(addr)
        if stub:
            r0 = stub(self, [uc.reg_read(r) for r in _ARGS])
            uc.reg_write(arm.UC_ARM_REG_R0, r0 or 0)
            uc.reg_write(arm.UC_ARM_REG_PC, uc.reg_read(arm.UC_ARM_REG_LR))

    def call(self, addr, *args, limit=20_000_000):
        """Run a routine to its end and return r0. RuntimeError if it leaves the known memory or does not come back."""
        for reg, value in zip(_ARGS, args):
            self.uc.reg_write(reg, value & 0xFFFFFFFF)
        self.uc.reg_write(arm.UC_ARM_REG_SP, CHIP_RAM + CHIP_RAM_SIZE - 0x100)
        self.uc.reg_write(arm.UC_ARM_REG_LR, STOP | 1)
        try:
            self.uc.emu_start(addr | 1, STOP, count=limit)
        except unicorn.UcError as e:
            raise RuntimeError(f'{e} at 0x{self.uc.reg_read(arm.UC_ARM_REG_PC):08x}') from e
        if self.uc.reg_read(arm.UC_ARM_REG_PC) & ~1 != STOP:
            raise RuntimeError(f'not finished after {limit} instructions, probably waiting for a register (see `reads`)')
        return self.uc.reg_read(arm.UC_ARM_REG_R0)


LCD_COMMAND, LCD_DATA, LCD_START = 0xA0450F80, 0xA0450F90, 0xA0450028


def record_panel(fw, addr, *args):
    """Run a screen routine and group what it sends: ['c', command, value, ...], ('ms', wait), (register, value).
    Returns the steps and None or the text of the error that ended the run."""
    emu, error, steps = Emulator(fw), None, []
    try:
        emu.call(addr, *args)
    except RuntimeError as e:
        error = str(e)
    for where, _, value in emu.log:
        if where == 'wait':
            steps.append(('ms', value))
        elif where == LCD_COMMAND:
            steps.append(['c', value & 255])
        elif where == LCD_DATA and steps and isinstance(steps[-1], list):
            steps[-1].append(value & 255)
        elif where != LCD_START:                # chip select and speed, written before every command
            steps.append((hex(where), hex(value)))
    return steps, error
