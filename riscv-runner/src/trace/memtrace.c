#include "trace_internal.h"

#include <err.h>
#include <inttypes.h>
#include <stdlib.h>

#include <utils/disasm.h>
#include <utils/log.h>

static const char filename[] = "runner-memtrace.log";

struct MemTrace {
  FILE *file;
  const TraceMemoryTarget *targets;
  size_t count;
};

MemTrace *memtrace_open(const char *dir, const TraceMemoryTarget *targets, size_t count) {
  MemTrace *trace = malloc(sizeof(*trace));
  if (!trace) err(EXIT_FAILURE, "allocate memtrace");
  *trace = (MemTrace){
      .file = open_log_file(dir, filename, "w"),
      .targets = targets,
      .count = count,
  };
  return trace;
}

void memtrace_record(const MemTrace *trace, const rv_sim_retire_trace_t *retire) {
  if (retire->mem_op == RV_SIM_MEM_NONE) return;

  // 哪怕只碰到目标区间的一个字节，也把整次访存记下来。
  FILE *file = trace->file;
  uint64_t begin = retire->mem_addr;
  uint64_t end = begin + retire->mem_size;
  char text[DISASM_TEXT_SIZE];
  bool wrote = false;
  for (size_t i = 0; i < trace->count; ++i) {
    const TraceMemoryTarget *target = &trace->targets[i];
    if (end <= target->begin || target->end <= begin) continue;

    if (!wrote) disassemble(text, retire->pc, retire->instr);
    fprintf(file, "instid=%" PRIu64 " pc=0x%08" PRIx32 " instr=0x%08" PRIx32
                  " asm=\"%s\" mem[0x%08" PRIx64 ",%" PRIu64 "] %s"
                  " addr=0x%08" PRIx32 " size=%u data=0x%08" PRIx32 "\n",
            retire->instid, retire->pc, retire->instr, text,
            target->begin, target->end - target->begin,
            retire->mem_op == RV_SIM_MEM_WRITE ? "write" : "read",
            retire->mem_addr, (unsigned)retire->mem_size,
            retire->mem_data & retire_memory_mask(retire->mem_size));
    wrote = true;
  }
  if (wrote) fflush(file);
}

bool memtrace_close(MemTrace *trace) {
  bool ok = close_log_file(trace->file, filename);
  free(trace);
  return ok;
}
