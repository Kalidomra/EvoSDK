/* EVX header at Bank 2 + 0. The firmware owns the last 256 bytes. */
ENTRY(evo_flash_entry)
MEMORY {
  XIP (rx) : ORIGIN = 0x08100100, LENGTH = 1M - 512
  RAM (rw) : ORIGIN = 0x24008000, LENGTH = 444K
}
SECTIONS {
  .text : {
    KEEP(*(.text.flash_entry))
    *(.text .text.* .flash.code*)
    *(.rodata .rodata.* .flash.data*)
    *(.ARM.extab*)
    . = ALIGN(8);
  } > XIP
  .ARM.exidx : { *(.ARM.exidx*) } > XIP
  .data : {
    __stage2_data_start__ = .;
    *(.data .data.*)
    . = ALIGN(8);
    __stage2_data_end__ = .;
  } > RAM AT> XIP
  __stage2_data_load__ = LOADADDR(.data);
  __stage2_flash_end__ = LOADADDR(.data) + SIZEOF(.data);
  .bss (NOLOAD) : {
    . = ALIGN(8);
    __bss_start__ = .;
    *(.bss .bss.*) *(COMMON)
    . = ALIGN(8);
    __bss_end__ = .;
  } > RAM
  __stage2_heap_start__ = __bss_end__;
  __stage2_heap_end__ = ORIGIN(RAM) + LENGTH(RAM);
  ASSERT((evo_flash_entry & ~1) == ORIGIN(XIP), "EVX must start with the entry stub")
  ASSERT(__stage2_flash_end__ <= ORIGIN(XIP) + LENGTH(XIP), "EVX exceeds Bank 2")
  ASSERT(__bss_end__ <= 0x24077000, "Engine RAM overlaps protected vectors")
}
