#define _GNU_SOURCE 1
#include <utils/log.h>

#include <err.h>
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static FILE *log_file;

static void make_dir(const char *path) {
  if (mkdir(path, 0777) != 0 && errno != EEXIST) {
    err(EXIT_FAILURE, "mkdir %s", path);
  }
}

static void make_log_dir(const char *path) {
  char *dir = strdup(path);
  if (!dir) err(EXIT_FAILURE, "copy log directory");

  // 遇到斜杠就先建前面那一级，最后再建完整的日志目录。
  for (char *slash = strchr(dir + 1, '/'); slash; slash = strchr(slash + 1, '/')) {
    *slash = '\0';
    make_dir(dir);
    *slash = '/';
  }
  make_dir(dir);
  free(dir);
}

FILE *open_log_file(const char *dir, const char *name, const char *mode) {
  char *path;
  if (asprintf(&path, "%s/%s", dir, name) < 0) err(EXIT_FAILURE, "format log path");
  FILE *file = fopen(path, mode);
  if (!file) err(EXIT_FAILURE, "open %s", path);
  free(path);
  return file;
}

bool close_log_file(FILE *file, const char *name) {
  // 有些错误在写入时已发生，剩余的缓冲数据要等到 fclose 才能写完。
  bool write_failed = ferror(file) != 0;
  if (fclose(file) != 0) {
    runner_log(true, "cannot write %s: %s\n", name, strerror(errno));
    return false;
  }
  if (write_failed) runner_log(true, "cannot write %s\n", name);
  return !write_failed;
}

void init_log(const char *dir) {
  make_log_dir(dir);
  log_file = open_log_file(dir, "runner.log", "w");
  runner_log(false, "runner log dir: %s\n", dir);
}

void close_log(void) {
  fclose(log_file);
}

void runner_log(bool to_stderr, const char *format, ...) {
  va_list args;
  va_start(args, format);
  if (to_stderr) {
    // vfprintf 会用掉这份参数。要写两遍，就给 stderr 单独留一份。
    va_list copy;
    va_copy(copy, args);
    vfprintf(stderr, format, copy);
    va_end(copy);
    fflush(stderr);
  }
  vfprintf(log_file, format, args);
  va_end(args);
  fflush(log_file);
}
