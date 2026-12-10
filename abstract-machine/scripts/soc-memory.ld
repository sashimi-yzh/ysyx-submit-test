__am_image_load_base = 0x30000000;
__am_image_max_size = 0x01000000;
__am_reset_vector = __am_image_load_base;
__am_sram_base = 0x0f000000;
__am_sram_size = 0x00002000;
__am_sdram_base = 0xa0000000;
__am_sdram_size = 0x08000000;

MEMORY {
  flash (rx)  : ORIGIN = __am_image_load_base, LENGTH = __am_image_max_size
  sram  (rwx) : ORIGIN = __am_sram_base,       LENGTH = __am_sram_size
  sdram (rwx) : ORIGIN = __am_sdram_base,      LENGTH = __am_sdram_size
}

REGION_ALIAS("REGION_DATA", sdram);
REGION_ALIAS("REGION_DATA_LOAD", flash);
