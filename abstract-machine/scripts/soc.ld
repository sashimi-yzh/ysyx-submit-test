ENTRY(_start)

SECTIONS {
  .bootloader_stage1 ORIGIN(flash) : {
    . = __am_reset_vector - __am_image_load_base;
    _bootloader_stage1_start = .;
    KEEP(*(entry))
    KEEP(*(.bootloader.stage1))
    _bootloader_stage1_end = .;
  } > flash
  _bootloader_stage1_load_start = LOADADDR(.bootloader_stage1);
  _bootloader_stage1_load_end = LOADADDR(.bootloader_stage1) + SIZEOF(.bootloader_stage1);

  .bootloader_stage2 ORIGIN(sram) : {
    _bootloader_stage2_start = .;
    KEEP(*(.bootloader.stage2))
    _bootloader_stage2_end = .;
  } > sram AT> flash
  _bootloader_stage2_load_start = LOADADDR(.bootloader_stage2);
  _bootloader_stage2_load_end = LOADADDR(.bootloader_stage2) + SIZEOF(.bootloader_stage2);

  /* 应用在 SDRAM 中运行，初始内容存放在 Flash。 */
  .text ORIGIN(sdram) : {
    _text_start = .;
    *(.text .text.*)
    *(.init .fini)
    _text_end = .;
  } > sdram AT> flash
  _text_load_start = LOADADDR(.text);
  _text_load_end = LOADADDR(.text) + SIZEOF(.text);

  .rodata : ALIGN(8) {
    _rodata_start = .;
    *(.rodata .rodata.* .srodata .srodata.*)
    _rodata_end = .;
  } > sdram AT> flash
  _rodata_load_start = LOADADDR(.rodata);
  _rodata_load_end = LOADADDR(.rodata) + SIZEOF(.rodata);

  .data : ALIGN(16) {
    _data_start = .;
    PROVIDE(__global_pointer$ = . + 0x800);
    *(.data .data.* .sdata .sdata.*)
    _data_end = .;
  } > sdram AT> flash
  _data_load_start = LOADADDR(.data);
  _data_load_end = LOADADDR(.data) + SIZEOF(.data);

  .bss (NOLOAD) : ALIGN(16) {
    _bss_start = .;
    *(.bss .bss.* .sbss .sbss.*) *(COMMON)
    _bss_end = .;
  } > sdram

  _heap_start = ALIGN(_bss_end, 0x1000);
  _flash_image_end = _data_load_end;
  _heap_end = ORIGIN(sdram) + LENGTH(sdram);
  _stack_bottom = ORIGIN(sram);
  _stack_pointer = ORIGIN(sram) + LENGTH(sram);
  end = _heap_start;
  _end = _heap_start;

  /DISCARD/ : { *(.eh_frame .eh_frame.* .comment) }
}

ASSERT(__am_reset_vector >= __am_image_load_base, "reset vector precedes image load base")
ASSERT(_start == __am_reset_vector, "entry must match reset vector")
ASSERT(_data_load_end <= __am_image_load_base + __am_image_max_size,
       "image exceeds the configured load window")
ASSERT(_heap_start < _heap_end, "image leaves no room for heap")
ASSERT(__am_reset_vector < __am_image_load_base + __am_image_max_size,
       "reset vector lies outside the image")
ASSERT(_bootloader_stage2_start >= ORIGIN(sram) &&
       _bootloader_stage2_end <= ORIGIN(sram) + LENGTH(sram),
       "second-stage bootloader exceeds SRAM")
ASSERT(_text_start >= ORIGIN(sdram) && _bss_end <= ORIGIN(sdram) + LENGTH(sdram),
       "application sections lie outside SDRAM")
ASSERT(_stack_bottom < _stack_pointer && _stack_pointer <= ORIGIN(sram) + LENGTH(sram),
       "stack lies outside SRAM")
