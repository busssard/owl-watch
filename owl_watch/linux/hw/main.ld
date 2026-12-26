/* The program lies in the memory outside, which is slow: every instruction and every number takes about 0.12 us. The 8 KB inside the chip are
 * twenty times as fast. The loader has finished when we start, so all of them are ours: the drawing code, the two pin bus, the division, one row
 * of the picture, and at the top the stack for the core (see inside() in main.c). */
ENTRY(_start)
SECTIONS {
  . = 0x00020000;
  .text : { *(.text._start) *(EXCLUDE_FILE(*gfx.o *_divsi3.o *_udivsi3.o) .text*) *(.text.slow) *(.rodata*) . = ALIGN(4); }
  __fast_load = .;
  .fast 0x70008000 : AT(__fast_load) { __fast_start = .; *gfx.o(.text) *(.fastcode) *_divsi3.o(.text*) *_udivsi3.o(.text*) . = ALIGN(4); __fast_end = .; }
  .fastbss (NOLOAD) : { *(.bss.fast) . = ALIGN(4); __fast_free = .; }
  ASSERT(__fast_free <= 0x70009800, "fast part too big, the core needs 2 KB of stack")
  . = __fast_load + SIZEOF(.fast);
  .data : AT(__fast_load + SIZEOF(.fast)) { *(.data*) . = ALIGN(4); }
  .bss : { __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); __bss_end = .; }
  ASSERT(__bss_end <= 0x00300000, "too big")
  /DISCARD/ : { *(.ARM*) *(.comment) *(.note*) }
}
