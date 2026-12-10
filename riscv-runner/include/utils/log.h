#pragma once

#include <stdbool.h>
#include <stdio.h>

FILE *open_log_file(const char *dir, const char *name, const char *mode);
bool close_log_file(FILE *file, const char *name);
void init_log(const char *dir);
void close_log(void);
// 每条消息都进 runner.log。有需要时也往 stderr 写一份。
void runner_log(bool to_stderr, const char *format, ...)
    __attribute__((format(printf, 2, 3)));
