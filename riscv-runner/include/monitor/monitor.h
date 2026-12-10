#pragma once

#include <cpu/cpu.h>

typedef enum {
  MONITOR_READY = -1,
  // 只看帮助或参数有误时，main 直接把这里的值作为退出码。
  MONITOR_HELP = 0,
  MONITOR_BAD_ARGS = 2,
} MonitorStatus;

MonitorStatus init_monitor(Runner *runner, int argc, char *argv[]);
int close_monitor(Runner *runner);
