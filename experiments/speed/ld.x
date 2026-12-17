/* Memory layout for mini.cpp: everything in one block, starting at 0. */
SECTIONS
{
  . = 0;
  .text : { *(.start) *(.text*) }
  .rodata : { *(.rodata*) *(.srodata*) }
  .data : { *(.data*) *(.sdata*) }
  .bss : { *(.bss*) *(.sbss*) *(COMMON) }
  .tail : { LONG(0) }
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.riscv.attributes) }
}
