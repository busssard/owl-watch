# SPDX-License-Identifier: GPL-3.0-or-later
"""The way out of the sound for machine.py. The original decodes and mixes in its own tasks as in the watch, here only the signal processor is played: it takes
samples out of a ring in its memory, as many as the clock of the kernel allows, and tells the original after each portion. Nothing is ever heard, the samples
are collected in s.heard as numbers.

What was found in the code of the original (0x10086522 handler, 0x10086086 how much is waiting, 0x1008659C start, 0x1003AA44 the interrupt behind it):
  0x82250000  the ring, 16 bit each        0x82207E10  the next one that is taken, written by the processor
  0x82207E0E  the first one that is not yet ready        0x82207E66  how many are taken until the original is told again
  0xF00E5350  size of the ring             0xF00E5356  samples a second
The ring always holds both sides, left and right in turns: one channel is written twice (0x10086BF8 with 0x10056654). s.heard is the left one."""
from machine import *

RING, READY, TAKEN, PORTION, SIZE, RATE, TELL, MAGIC = 0x82250000, 0x82207E0E, 0x82207E10, 0x82207E66, 0xF00E5350, 0xF00E5356, 0x1003AA44, 5


class Speaker:
    def __init__(s, w):
        s.w, s.heard, s.rate, s.rest, s.due, s.silent, s.starts, s.off, s.told = w, [], 0, 0.0, 0, 0, [], False, 0
        inner = w.tick
        def tick(n=1):
            for _ in range(n): inner(1); s.step()
        w.tick = tick
    def r16(s, a): return s.w.regs.get(a & ~3, 0) >> 8 * (a & 2) & 0xFFFF
    def w16(s, a, v): s.w.regs[a & ~3] = s.w.regs.get(a & ~3, 0) & ~(0xFFFF << 8 * (a & 2)) | (v & 0xFFFF) << 8 * (a & 2)
    def hooked(s): return any(s.w.r16(0xF0097568 + 2 * i) == MAGIC for i in range(5))
    def step(s):
        """one tick of 4.615 ms"""
        w = s.w
        if s.off or not s.hooked(): s.due = 0; s.silent += 1; return
        size, s.rate = w.r16(SIZE), w.r16(RATE)
        if not size or not s.rate: return
        if s.silent > 0: s.starts.append((w.ticks, len(s.heard), s.rate)); s.silent = 0; s.rest = 0.0
        s.rest += s.rate * TICK_US / 1e6; n = 2 * int(s.rest); s.rest -= n // 2; at, end = s.r16(TAKEN) % size, s.r16(READY) % size; k = min(n, (end - at) % size & ~1)
        s.heard += [((v := s.r16(RING + 2 * ((at + i) % size))) ^ 0x8000) - 0x8000 for i in range(0, k, 2)]; s.w16(TAKEN, (at + k) % size); s.due += n
        if s.due >= max(s.r16(PORTION), 40): s.due = 0; s.told += 1; w.guest(TELL, MAGIC)
