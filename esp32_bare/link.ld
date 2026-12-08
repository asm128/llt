ENTRY(_start)
ets_printf = 0x40007d54;
MEMORY {
  drom (r) : ORIGIN = 0x3F400020, LENGTH = 0x10000
  iram (rx) : ORIGIN = 0x40080000, LENGTH = 0x20000
  dram (rw) : ORIGIN = 0x3FFB0000, LENGTH = 0x20000
}
SECTIONS {
  .rodata_desc : { KEEP(*(.rodata_desc)) } > drom
  .text : { *(.literal .literal.*) *(.text .text.*) } > iram
  .rodata : { *(.rodata .rodata.*) } > dram
  .data : { *(.data .data.*) } > dram
  .bss (NOLOAD) : { *(.bss .bss.*) *(COMMON) } > dram
}
