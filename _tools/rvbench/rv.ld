/* RV64 对比基准的最小链接脚本：全部放到 sparse 内存 0x80000000 之后。
   用 lld 的默认脚本会把 .sdata/.data 放到 0x10000 之类的低地址，spike 拒绝装载。 */
ENTRY(_start)
SECTIONS
{
  . = 0x80001000;
  .text : { *(.text.start) *(.text .text.*) }
  .rodata : { *(.rodata .rodata.*) *(.srodata .srodata.*) }
  . = ALIGN(16);
  .data : { *(.data .data.*) *(.sdata .sdata.*) }
  . = ALIGN(16);
  .bss : { *(.bss .bss.*) *(.sbss .sbss.*) *(COMMON) }
  /DISCARD/ : { *(.riscv.attributes) *(.comment) }
}
