#include <monitor/monitor.h>
#include <monitor/sdb.h>

int main(int argc, char *argv[]) {
  Runner runner;
  MonitorStatus status = init_monitor(&runner, argc, argv);
  if (status != MONITOR_READY) return status;

  sdb_mainloop(&runner);
  return close_monitor(&runner);
}
