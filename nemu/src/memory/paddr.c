/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <memory/host.h>
#include <memory/paddr.h>
#include <device/mmio.h>
#include <isa.h>

#if   defined(CONFIG_PMEM_MALLOC)
static uint8_t *pmem = NULL;
#else // CONFIG_PMEM_GARRAY
static uint8_t pmem[CONFIG_MSIZE] PG_ALIGN = {};
#endif

#ifdef CONFIG_TARGET_SHARE
#define MROM_BASE 0x20000000u
#define MROM_SIZE 0x1000       /* 4KB */
#define SRAM_BASE 0x0f000000u
#define SRAM_SIZE 0x2000       /* 8KB */
#define FLASH_BASE 0x30000000u
#define FLASH_SIZE 0x01000000  /* 16 MiB，与 SoC 仿真后端一致 */
#define PSRAM_BASE 0x80000000u
#define PSRAM_SIZE 0x00400000  /* 4 MiB，与 SoC PSRAM 映射一致 */
#define SDRAM_BASE 0xa0000000u
#define SDRAM_SIZE 0x08000000  /* 128 MiB，两组 32-bit rank 字扩展 */

static uint8_t mrom[MROM_SIZE] PG_ALIGN = {};
static uint8_t sram[SRAM_SIZE] PG_ALIGN = {};
static uint8_t flash[FLASH_SIZE] PG_ALIGN = {};
static uint8_t psram[PSRAM_SIZE] PG_ALIGN = {};
static uint8_t sdram[SDRAM_SIZE] PG_ALIGN = {};

static inline bool in_mrom(paddr_t a) { return a - MROM_BASE < MROM_SIZE; }
static inline bool in_sram(paddr_t a) { return a - SRAM_BASE < SRAM_SIZE; }
static inline bool in_flash(paddr_t a) { return a - FLASH_BASE < FLASH_SIZE; }
static inline bool in_psram(paddr_t a) { return a - PSRAM_BASE < PSRAM_SIZE; }
static inline bool in_sdram(paddr_t a) { return a - SDRAM_BASE < SDRAM_SIZE; }

static inline bool in_soc_mem(paddr_t a) {
  return in_mrom(a) || in_sram(a) || in_flash(a) ||
         in_psram(a) || in_sdram(a);
}
#endif

uint8_t* guest_to_host(paddr_t paddr) {
#ifdef CONFIG_TARGET_SHARE
  if (in_psram(paddr)) {
    return psram + paddr - PSRAM_BASE;
  } else if (in_mrom(paddr)) {
    return mrom + paddr - MROM_BASE;
  } else if (in_sram(paddr)) {
    return sram + paddr - SRAM_BASE;
  } else if (in_flash(paddr)) {
    return flash + paddr - FLASH_BASE;
  } else if (in_sdram(paddr)) {
    return sdram + paddr - SDRAM_BASE;
  }
#endif
  return pmem + paddr - CONFIG_MBASE; 
}
paddr_t host_to_guest(uint8_t *haddr) {
#ifdef CONFIG_TARGET_SHARE
  uintptr_t host = (uintptr_t)haddr;
  uintptr_t psram_host = (uintptr_t)psram;
  if (host - psram_host < PSRAM_SIZE) {
    return PSRAM_BASE + host - psram_host;
  }
  uintptr_t sdram_host = (uintptr_t)sdram;
  if (host - sdram_host < SDRAM_SIZE) {
    return SDRAM_BASE + host - sdram_host;
  }
#endif
  return haddr - pmem + CONFIG_MBASE;
}

static word_t pmem_read(paddr_t addr, int len) {
  word_t ret = host_read(guest_to_host(addr), len);
  return ret;
}

static void pmem_write(paddr_t addr, int len, word_t data) {
  host_write(guest_to_host(addr), len, data);
}

static void out_of_bound(paddr_t addr) {
  panic("address = " FMT_PADDR " is out of bound of pmem [" FMT_PADDR ", " FMT_PADDR "] at pc = " FMT_WORD,
      addr, PMEM_LEFT, PMEM_RIGHT, cpu.pc);
}

void init_mem() {
#if   defined(CONFIG_PMEM_MALLOC)
  pmem = malloc(CONFIG_MSIZE);
  assert(pmem);
#endif
  IFDEF(CONFIG_MEM_RANDOM, memset(pmem, rand(), CONFIG_MSIZE));
  Log("physical memory area [" FMT_PADDR ", " FMT_PADDR "]", PMEM_LEFT, PMEM_RIGHT);
}

word_t paddr_read(paddr_t addr, int len) {//
  if (likely(in_pmem(addr))) {
    word_t ret = pmem_read(addr, len);
#ifdef CONFIG_MTRACE
    if (CONFIG_MTRACE_COND) {
      log_write("[pmem read ] addr = " FMT_PADDR " len = %d data = " FMT_WORD " pc = " FMT_WORD "\n",
          addr, len, ret, cpu.pc);
    }
#endif
    return ret;
  }
#ifdef CONFIG_TARGET_SHARE
  if (in_soc_mem(addr)) {
    word_t ret = pmem_read(addr, len);
    return ret;
  }
#endif
  IFDEF(CONFIG_DEVICE, return mmio_read(addr, len));
  out_of_bound(addr);
  return 0;
}

void paddr_write(paddr_t addr, int len, word_t data) {
if (likely(in_pmem(addr))) {
    pmem_write(addr, len, data);
    return;
  }
#ifdef CONFIG_TARGET_SHARE
  if (in_soc_mem(addr)) {
  if (in_mrom(addr) || in_flash(addr)) {
    printf(ANSI_FMT("nemu Warning: write to ROM at addr = " FMT_PADDR " pc = " FMT_WORD, ANSI_FG_RED) "\n", addr, cpu.pc);
    return;
  }
#ifdef CONFIG_MTRACE
    if (CONFIG_MTRACE_COND) {
      log_write("[pmem write] addr = " FMT_PADDR " len = %d data = " FMT_WORD " pc = " FMT_WORD "\n",
          addr, len, data, cpu.pc);
    }
#endif
    pmem_write(addr, len, data); 
    return; 
  }
#endif
  IFDEF(CONFIG_DEVICE, mmio_write(addr, len, data); return);
  out_of_bound(addr);
}//
