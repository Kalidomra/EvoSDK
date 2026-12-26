ENTRY(_start)
MEMORY {
  BOOT (rx) : ORIGIN = 0x24000000, LENGTH = 32K
}
SECTIONS {
  .text : {
    KEEP(*(.text.entry))
    *(.text .text.* .rodata .rodata.* .ARM.extab*)
  } > BOOT
  .ARM.exidx : { *(.ARM.exidx*) } > BOOT
  .manifest : { KEEP(*(.manifest)) } > BOOT
  ASSERT((_start & ~1) == ORIGIN(BOOT), "Invalid bootstrap entry")
  ASSERT(SIZEOF(.manifest) == 108, "Invalid EVX manifest")
}
