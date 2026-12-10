#include "trace_internal.h"

#include <err.h>
#include <inttypes.h>
#include <stdlib.h>

#include <utils/disasm.h>
#include <utils/log.h>

static const char filename[] = "runner-regtrace.log";
enum { RV32_GPR_COUNT = 32 };

struct RegTrace {
  FILE *file;
  const TraceRegisterTarget *targets;
  size_t count;
  uint32_t gpr[RV32_GPR_COUNT];
  bool gpr_known[RV32_GPR_COUNT];
};

RegTrace *regtrace_open(const char *dir, const TraceRegisterTarget *targets, size_t count,
                        const LoadedModel *dut) {
  RegTrace *trace = malloc(sizeof(*trace));
  if (!trace) err(EXIT_FAILURE, "allocate regtrace");
  *trace = (RegTrace){
      .file = open_log_file(dir, filename, "w"),
      .targets = targets,
      .count = count,
  };

  // 读 DUT 的复位值，首条写回也能判断寄存器是否真的变化。
  for (size_t i = 0; i < count; ++i) {
    const TraceRegisterTarget *target = &targets[i];
    uint64_t value;
    if (target->kind == RV_SIM_REG_GPR &&
        model_read_register(dut, target->kind, target->index, &value) == 0) {
      trace->gpr[target->index] = (uint32_t)value;
      trace->gpr_known[target->index] = true;
    }
  }
  return trace;
}

static bool record_gpr_write(RegTrace *trace, const rv_sim_retire_trace_t *retire) {
  unsigned index = retire->gpr_waddr;
  if (!retire->gpr_we || index >= RV32_GPR_COUNT) return false;

  bool changed = trace->gpr_known[index] && trace->gpr[index] != retire->gpr_wdata;
  trace->gpr[index] = retire->gpr_wdata;
  trace->gpr_known[index] = true;
  return changed;
}

void regtrace_record(RegTrace *trace, const rv_sim_retire_trace_t *retire) {
  FILE *file = trace->file;
  bool gpr_changed = record_gpr_write(trace, retire);
  uint32_t next_pc = retire_next_pc(retire);
  char text[DISASM_TEXT_SIZE];
  bool wrote = false;
  for (size_t i = 0; i < trace->count; ++i) {
    const TraceRegisterTarget *target = &trace->targets[i];
    bool is_pc = target->kind == RV_SIM_REG_PC;
    bool changed = is_pc ? next_pc != retire->pc : gpr_changed && retire->gpr_waddr == target->index;
    if (!changed) continue;

    if (!wrote) disassemble(text, retire->pc, retire->instr);
    fprintf(file, "instid=%" PRIu64 " pc=0x%08" PRIx32 " instr=0x%08" PRIx32
                  " asm=\"%s\" %s <- 0x%08" PRIx32 "\n",
            retire->instid, retire->pc, retire->instr, text, target->name,
            is_pc ? next_pc : retire->gpr_wdata);
    wrote = true;
  }
  if (wrote) fflush(file);
}

bool regtrace_close(RegTrace *trace) {
  bool ok = close_log_file(trace->file, filename);
  free(trace);
  return ok;
}
