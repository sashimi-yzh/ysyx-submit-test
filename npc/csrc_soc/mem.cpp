#include "soc.h"

// SoC 仿真的存储器后端: 把程序镜像映射到地址空间上
// ysyxSoC 里 flash(0x30000000) 和 MROM(0x20000000) 是只读设备
// 分别通过 DPI-C 的 flash_read / mrom_read 取数

std::vector<uint8_t> mrom;
std::vector<uint8_t> flash;

long soc_load_image(const char *filename) {
    FILE *fp = fopen(filename, "rb");
    if (fp == NULL) {
        fprintf(stderr, "Error: cannot open image file %s\n", filename);
        exit(1);
    }
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    if (size <= 0 || size > FLASH_SIZE) {
        fprintf(stderr, "Error: image size %ld is invalid (flash capacity: %d bytes)\n",
                size, FLASH_SIZE);
        fclose(fp);
        exit(1);
    }
    flash.assign(FLASH_SIZE, 0xff);
    fseek(fp, 0, SEEK_SET);
    size_t bytes_read = fread(flash.data(), 1, (size_t)size, fp);
    fclose(fp);
    if (bytes_read != (size_t)size) {
        fprintf(stderr, "Error: failed to read complete image %s\n", filename);
        exit(1);
    }
    printf("\033[1;34mLoaded %zu bytes into flash at 0x%08x from %s\033[0m\n",
           bytes_read, FLASH_BASE, filename);
    return (long)bytes_read;
}

extern "C" void flash_read(int32_t addr, int32_t *data){ 
    *data = (int32_t)soc_read_word_flash((uint32_t)addr);
    return;
}

extern "C" void mrom_read(int32_t addr, int32_t *data) {
    *data = (int32_t)soc_read_word_mrom((uint32_t)addr);
    return;
}

uint32_t soc_read_word_mrom(uint32_t addr) {
    int64_t off = (int64_t)(addr & ~3u) - (int64_t)MROM_BASE;
    uint32_t data = 0;
    for (int i = 0; i < 4; i++) {
        int64_t idx = off + i;
        uint8_t byte = (idx >= 0 && idx < (int64_t)mrom.size()) ? mrom[idx] : 0;
        data |= (uint32_t)byte << (8 * i);
    }
    return data;
}

uint32_t soc_read_word_flash(uint32_t addr) {
    int64_t off = (int64_t)(addr & ~3u);
    uint32_t data = 0;
    for (int i = 0; i < 4; i++) {
        int64_t idx = off + i;
        uint8_t byte = (idx >= 0 && idx < (int64_t)flash.size()) ? flash[idx] : 0xff;
        data |= (uint32_t)byte << (8 * i);
    }
    return data;
}

