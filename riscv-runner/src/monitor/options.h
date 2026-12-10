#pragma once

#include <trace/trace.h>

// 路径直接用 argv 里的字符串。轨迹目标单独分配，由 monitor 释放。
typedef struct {
  const char *dut_path;
  const char *image_path;
  const char *ref_path;
  const char *log_dir;
  bool enable_sdb;
  TraceOptions trace;
} RunOptions;

typedef enum {
  OPTIONS_OK,
  OPTIONS_HELP,
  OPTIONS_ERROR
} ParseStatus;

ParseStatus parse_options(int argc, char **argv, RunOptions *options);
void print_usage(const char *program);
