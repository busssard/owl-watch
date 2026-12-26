/* Places: see stock.h. build.sh takes .gate, .code, .more and .data apart, each is a step of its own in image.json.
 * The program lies in two rooms: the functions of the core (owl.o) in .code, everything else in .more. Both work as one, a call reaches 4 MB. Until 26 December 2026 the linker
 * shared them out by itself (--enable-non-contiguous-regions), but then it crashed now and then when the first room was full. If one is full now, it says so */
ENTRY(owl_gate)
MEMORY {
  gate (rx) : ORIGIN = 0x10186A00, LENGTH = 0x600
  code (rx) : ORIGIN = 0x10187000, LENGTH = 0x2C7F8
  more (rx) : ORIGIN = 0x100FACE0, LENGTH = 0x11C9C
  data (r)  : ORIGIN = 0x903CD000, LENGTH = 0x8000
  ram (rw)  : ORIGIN = 0xF01A2B40, LENGTH = 0x7F000
}
SECTIONS {
  .gate : { KEEP(*(.gate)) KEEP(*(.gate.name)) . = ALIGN(4); } > gate
  .code : { KEEP(*(.head)) *owl.o(.text*) *(.glue_7*) *(.vfp11_veneer) *(.v4_bx) *(.iplt) . = ALIGN(4); __code_end = .; } > code
  .more : { __more = .; *(.text*) *(EXCLUDE_FILE(*font.o) .rodata* .rodata.F14* .rodata.SIN90) . = ALIGN(4); __more_end = .; } > more
  .keep (NOLOAD) : { *(.keep) . = ALIGN(4); } > ram                      /* never cleared by us */
  .data : { __data = .; *(.rodata*) *(.data*) *(.rel.iplt) *(.igot*) . = ALIGN(4); __data_end = .; } > ram AT > data
  .bss (NOLOAD) : { __bss = .; *(.bss*) *(COMMON) . = ALIGN(4); __bss_end = .; } > ram
  __data_from = LOADADDR(.data);
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.note*) *(.debug*) }
  .comment 0 : { *(.comment) }                                             /* only in the elf file. build.sh stops at any section that has no place here */
  .ARM.attributes 0 : { *(.ARM.attributes) }
  .symtab 0 : { *(.symtab) } .strtab 0 : { *(.strtab) } .shstrtab 0 : { *(.shstrtab) }
}
