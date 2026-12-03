/* RM 平面镜像布局：从 0 开始，便于 rmsim/spike-rm 平面镜像差分 */
ENTRY(_start)
SECTIONS {
  . = 0x0;
  .text   : { *(.text*) }
  . = ALIGN(8);
  .rodata : { *(.rodata*) }
  . = ALIGN(8);
  .data   : { *(.data*) }
  . = ALIGN(8);
  .bss    : { *(.bss*) *(COMMON) }
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
