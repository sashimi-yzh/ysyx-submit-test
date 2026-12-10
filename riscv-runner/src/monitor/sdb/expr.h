#pragma once

#include <stdbool.h>

#include <model/model.h>

typedef struct {
  uint32_t value;
  bool has_dynamic_dependency; // 表达式里有没有读寄存器或内存。
  char error[160];
} ExprResult;

bool expr_eval(const char *source, const LoadedModel *dut, ExprResult *result);
