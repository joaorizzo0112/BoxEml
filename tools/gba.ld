ENTRY(_start)
SECTIONS {
 . = 0x08000000;
 .text : { KEEP(*(.header)) *(.text.start) *(.text*) *(.rodata*) }
 .ARM.exidx : { *(.ARM.exidx*) }
 . = 0x03000000;
 .data : AT(LOADADDR(.text) + SIZEOF(.text) + SIZEOF(.ARM.exidx)) { _sdata = .; *(.data*) _edata = .; }
 _sidata = LOADADDR(.data);
 .bss (NOLOAD) : { _sbss = .; *(.bss*) *(COMMON) _ebss = .; }
 /DISCARD/ : { *(.comment) *(.note*) }
}
