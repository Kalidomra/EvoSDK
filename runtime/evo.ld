ENTRY(_start)
PHDRS {
  code PT_LOAD FLAGS(5);
  data PT_LOAD FLAGS(6);
}
MEMORY {
  APP (rwx) : ORIGIN = 0x24000000, LENGTH = 448K
}
SECTIONS {
  .text : {
    KEEP(*(.text.entry))
    KEEP(*(.text.main))
    *(.text .text.*)
    *(.rodata .rodata.*)
    . = ALIGN(4);
  } > APP :code
  .ARM.exidx : { *(.ARM.exidx*) } > APP :code
  .data : {
    *(.data .data.*)
    . = ALIGN(4);
  } > APP :data
  .bss (NOLOAD) : {
    . = ALIGN(4);
    __bss_start__ = .;
    *(.bss .bss.*) *(COMMON)
    . = ALIGN(4);
    __bss_end__ = .;
  } > APP :data
  ASSERT((_start & ~1) == ORIGIN(APP), "Place _start first in .text.entry or .text.main")
}
