#ifndef NEMU_UTILS_LOG_H
#define NEMU_UTILS_LOG_H

#include <stdbool.h>
#include <stdio.h>

// 模型各自写日志文件，DUT 也可输出到终端。
typedef struct {
  FILE *file;
  bool console;
} Logger;

// 打开由路径前缀和 .log 后缀组成的文件。
void log_open(Logger *logger, const char *path_prefix, bool console);
void log_close(Logger *logger);
void log_putc(Logger *logger, char ch);

#endif
