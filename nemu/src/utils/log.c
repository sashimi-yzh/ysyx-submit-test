#define _GNU_SOURCE 1
#include "utils/log.h"

#include <err.h>
#include <stdlib.h>

void log_open(Logger *logger, const char *path_prefix, bool console) {
  char *path;
  if (asprintf(&path, "%s.log", path_prefix) < 0)
    err(EXIT_FAILURE, "riscv-nemu: format log path");
  logger->file = fopen(path, "w");
  if (logger->file == NULL)
    err(EXIT_FAILURE, "riscv-nemu: open %s", path);
  free(path);
  logger->console = console;
}

void log_close(Logger *logger) {
  fclose(logger->file);
}

void log_putc(Logger *logger, char ch) {
  // 串口字符逐个刷新，终端立即显示输出。
  fputc((unsigned char)ch, logger->file);
  fflush(logger->file);
  if (logger->console) {
    fputc((unsigned char)ch, stdout);
    fflush(stdout);
  }
}
