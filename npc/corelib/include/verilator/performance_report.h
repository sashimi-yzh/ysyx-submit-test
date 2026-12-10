#pragma once

#include "verilator/signals.h"

void write_performance_report(const char *path, const PerformanceCounters *counters);
