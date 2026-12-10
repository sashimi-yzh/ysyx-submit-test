__am_ram_base = 0x80000000;
__am_ram_size = 0x08000000;
__am_image_load_base = __am_ram_base;
__am_image_max_size = __am_ram_size;
__am_reset_vector = __am_image_load_base;

MEMORY {
  ram (rwx) : ORIGIN = __am_ram_base, LENGTH = __am_ram_size
}

REGION_ALIAS("REGION_DATA", ram);
REGION_ALIAS("REGION_DATA_LOAD", ram);
