/***************************************************************************************
 * Copyright (c) 2014-2024 Zihao Yu, Nanjing University
 *
 * NEMU is licensed under Mulan PSL v2.
 * You can use this software according to the terms and conditions of the Mulan
 *PSL v2. You may obtain a copy of Mulan PSL v2 at:
 *          http://license.coscl.org.cn/MulanPSL2
 *
 * THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY
 *KIND, EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
 *NON-INFRINGEMENT, MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
 *
 * See the Mulan PSL v2 for more details.
 ***************************************************************************************/

#ifndef NEMU_CPU_DECODE_H
#define NEMU_CPU_DECODE_H

#include <stdlib.h>

#include <riscv_sim_api.h>

#include "common.h"

// RV32 译码所用的原始指令字。
typedef struct {
  word_t inst;
} ISADecodeInfo;

// 单次执行的临时状态，在一条指令结束时生成退休记录。
typedef struct Decode {
  vaddr_t pc;   // 当前指令地址
  vaddr_t snpc; // 顺序下一地址
  vaddr_t dnpc; // 实际下一地址
  ISADecodeInfo isa;
  struct {
    bool valid;
    word_t cause;
    word_t tval;
  } exception;
  rv_sim_retire_trace_t retire;
} Decode;

// 沿用上游的模式匹配。0 和 1 是固定位，? 是通配位。
// 展开扫描后，编译器可把字面量模式折叠为掩码比较。
__attribute__((always_inline)) static inline void
pattern_decode(const char *str, size_t len, uint64_t *key, uint64_t *mask,
               uint64_t *shift) {
  uint64_t pattern_key = 0, pattern_mask = 0, pattern_shift = 0;
#define PATTERN_STEP(i)                                                        \
  if ((i) >= len)                                                              \
    goto finish;                                                               \
  else {                                                                       \
    char c = str[i];                                                           \
    if (c != ' ') {                                                            \
      if (c != '0' && c != '1' && c != '?')                                    \
        abort();                                                               \
      pattern_key = (pattern_key << 1) | (c == '1' ? 1 : 0);                   \
      pattern_mask = (pattern_mask << 1) | (c == '?' ? 0 : 1);                 \
      pattern_shift = (c == '?' ? pattern_shift + 1 : 0);                      \
    }                                                                          \
  }

#define PATTERN_STEP2(i)                                                       \
  PATTERN_STEP(i);                                                             \
  PATTERN_STEP((i) + 1)
#define PATTERN_STEP4(i)                                                       \
  PATTERN_STEP2(i);                                                            \
  PATTERN_STEP2((i) + 2)
#define PATTERN_STEP8(i)                                                       \
  PATTERN_STEP4(i);                                                            \
  PATTERN_STEP4((i) + 4)
#define PATTERN_STEP16(i)                                                      \
  PATTERN_STEP8(i);                                                            \
  PATTERN_STEP8((i) + 8)
#define PATTERN_STEP32(i)                                                      \
  PATTERN_STEP16(i);                                                           \
  PATTERN_STEP16((i) + 16)
#define PATTERN_STEP64(i)                                                      \
  PATTERN_STEP32(i);                                                           \
  PATTERN_STEP32((i) + 32)
  PATTERN_STEP64(0);
  abort();
#undef PATTERN_STEP64
#undef PATTERN_STEP32
#undef PATTERN_STEP16
#undef PATTERN_STEP8
#undef PATTERN_STEP4
#undef PATTERN_STEP2
#undef PATTERN_STEP
finish:
  // 末尾连续的通配位由匹配时的右移跳过。
  *key = pattern_key >> pattern_shift;
  *mask = pattern_mask >> pattern_shift;
  *shift = pattern_shift;
}

#endif
