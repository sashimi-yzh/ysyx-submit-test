#include "trace_internal.h"

#include <inttypes.h>

#include <utils/disasm.h>
#include <utils/log.h>

static const char filename[] = "runner-exctrace.log";

FILE *exctrace_open(const char *dir) {
  return open_log_file(dir, filename, "w");
}

void exctrace_record(FILE *file, const rv_sim_retire_trace_t *retire) {
  const uint32_t mret = 0x30200073u;
  // 异常以模型提交的标记为准，普通跳转也可能到达 mtvec。
  if (!retire->trap_taken && retire->instr != mret) return;

  char text[DISASM_TEXT_SIZE];
  disassemble(text, retire->pc, retire->instr);
  fprintf(file, "instid=%" PRIu64 " pc=0x%08" PRIx32 " %s target=0x%08" PRIx32
                " mepc=0x%08" PRIx32 " mcause=0x%08" PRIx32 " mtval=0x%08" PRIx32
                " instr=0x%08" PRIx32 " asm=%s\n",
          retire->instid, retire->pc, retire->trap_taken ? "trap" : "mret",
          retire_next_pc(retire), retire->csr.mepc, retire->csr.mcause, retire->csr.mtval,
          retire->instr, text);
  fflush(file);
}

bool exctrace_close(FILE *file) {
  return close_log_file(file, filename);
}
