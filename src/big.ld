SECTIONS { . = 0x0A400000; .text : { *(.text.entry) *(.text*) } .data ALIGN(16) : { *(.rodata*) *(.data*) *(.lit*) *(.sdata*) *(.sbss*) *(.bss*) *(COMMON) LONG(0) . = ALIGN(64); }
 /DISCARD/ : { *(.reginfo) *(.MIPS.*) *(.pdr) *(.comment) *(.gnu.attributes) *(.mdebug*) *(.eh_frame) *(.note*) } }
