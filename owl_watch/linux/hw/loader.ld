ENTRY(_start)
SECTIONS { . = 0x70008000; .text : { *(.text._start) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); } .bss : { *(.bss*) *(COMMON) }
  ASSERT(. <= 0x70009000, "loader too big") /DISCARD/ : { *(.ARM*) *(.comment) *(.note*) } }
