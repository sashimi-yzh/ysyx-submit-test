ENTRY(_start)

MEMORY {
  mrom : ORIGIN = 0x20000000, LENGTH = 4K
  flash : ORIGIN = 0x30000000, LENGTH = 16M
  sram : ORIGIN = 0x0f000000, LENGTH = 8K
  psram : ORIGIN = 0x80000000, LENGTH = 4M
  sdram : ORIGIN = 0xa0000000, LENGTH = 128M
}

SECTIONS {

  . = ORIGIN(flash);

  .fsbl : ALIGN(4) {
    *(entry)
  } > flash AT> flash

  .ssbl : ALIGN(4) {
    _ssbl_start = .;
    *(.text._trm_init)
    . = ALIGN(4);
    _ssbl_end = .;
  } > sram AT> flash

  _ssbl_lma = LOADADDR(.ssbl);

  . = ORIGIN(sdram);

  .text : {
    _text_start = .;
    *(.text*)
    . = ALIGN(4);
    _text_end = .;
  } > sdram AT> flash

  _text_lma = LOADADDR(.text);
  etext = _text_end;
  _etext = _text_end;

  .rodata : ALIGN(4) {
    _rodata_start = .;
    *(.rodata*)
    *(.srodata*)
    . = ALIGN(4);
    _rodata_end = .;
  } > sdram AT> flash

  _rodata_lma = LOADADDR(.rodata);

  .data : ALIGN(4) {
    _data_start = .;
    *(.data*)
    *(.sdata*)
    . = ALIGN(4);
    _data_end = .;
  } > sdram AT> flash

  _data_lma = LOADADDR(.data);

  .bss (NOLOAD) : ALIGN(4) {
    _bss_start = .;
    *(.bss*)
    *(.sbss*)
    *(.scommon)
    *(COMMON)
    . = ALIGN(4);
    _bss_end = .;
  } > sdram

  . = ALIGN(8);
  _heap_start = .;                   /* 堆接在 .bss 之后, 免得和它们重叠 */
  _heap_end   = ORIGIN(sdram) + LENGTH(sdram);

  _stack_top  = ORIGIN(sram) + LENGTH(sram);
  _stack_pointer = _stack_top;

  ASSERT(_ssbl_end + 0x400 <= _stack_top,
         "SSBL overlaps the SRAM stack")

  PROVIDE(_data_extra_start = 0);
  PROVIDE(_data_extra_end = 0);
  PROVIDE(_data_extra_lma = 0);
  PROVIDE(_bss_extra_start = 0);
  PROVIDE(_bss_extra_end = 0);

  ASSERT(_heap_start <= _heap_end, "SDRAM data/bss overlaps heap end")

  end = .;
  _end = .;
}
