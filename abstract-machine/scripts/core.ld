ENTRY(_start)

PHDRS {
  text PT_LOAD FLAGS(5);       /* R | X */
  data PT_LOAD FLAGS(6);       /* R | W */
  stack PT_GNU_STACK FLAGS(6); /* R | W */
}

SECTIONS {
  .text __am_image_load_base : {
    _text_start = .;
    . = __am_reset_vector - __am_image_load_base;
    KEEP(*(entry))
    *(.text .text.*)
    *(.init .fini)
    _text_end = .;
  } > ram :text
  _text_load_start = LOADADDR(.text);
  _text_load_end = LOADADDR(.text) + SIZEOF(.text);

  .rodata : ALIGN(8) {
    _rodata_start = .;
    *(.rodata .rodata.* .srodata .srodata.*)
    _rodata_end = .;
  } > ram :text
  _rodata_load_start = LOADADDR(.rodata);
  _rodata_load_end = LOADADDR(.rodata) + SIZEOF(.rodata);

  /* 让 INSERT BEFORE .data 插入的扩展节也继承数据段。 */
  .data.segment : { } > ram :data

  .data : ALIGN(16) {
    _data_start = .;
    PROVIDE(__global_pointer$ = . + 0x800);
    *(.data .data.* .sdata .sdata.*)
    _data_end = .;
  } > ram :data
  _data_load_start = LOADADDR(.data);
  _data_load_end = LOADADDR(.data) + SIZEOF(.data);

  .bss (NOLOAD) : ALIGN(16) {
    _bss_start = .;
    *(.bss .bss.* .sbss .sbss.*) *(COMMON)
    _bss_end = .;
  } > ram :data

  _heap_start = ALIGN(_bss_end, 0x1000);
  _stack_pointer = ORIGIN(ram) + LENGTH(ram);
  _stack_bottom = _stack_pointer - 0x8000;
  _heap_end = _stack_bottom;
  end = _heap_start;
  _end = _heap_start;

  /DISCARD/ : { *(.eh_frame .eh_frame.* .comment) }
}

ASSERT(__am_reset_vector >= __am_image_load_base, "reset vector precedes image load base")
ASSERT(_start == __am_reset_vector, "entry must match reset vector")
ASSERT(_data_load_end <= __am_image_load_base + __am_image_max_size,
       "image exceeds the configured load window")
ASSERT(_heap_start < _heap_end, "image leaves no room for heap")
