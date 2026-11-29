SECTIONS {
  . = 0x80000000;

  .text : {
    *(.text .text.*)
    . = ALIGN(0x1000); 
    _trampoline = .;
    *(trampsec)
    . = ALIGN(0x1000);
    PROVIDE(ETEXT = .);
  }


  .rodata : {
    . = ALIGN(16);
    *(.srodata .srodata.*)
    . = ALIGN(16);
    *(.rodata .rodata.*)
  }

  .data : {
    . = ALIGN(16);
    *(.data .data.*)
    . = ALIGN(16);
    *(.sdata .sdata.*)

  }

  .bss : {
    . = ALIGN(16);
    *(.bss .bss.*)
    . = ALIGN(16);
    *(.sbss .sbss.*)
    *(COMMON) 
  }

  PROVIDE(END = .);
}