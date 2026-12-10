#include <trace/insttrace.h>

#include <err.h>
#include <inttypes.h>
#include <stdlib.h>

#include <model/model.h>
#include <utils/disasm.h>
#include <utils/host.h>
#include <utils/log.h>

struct InstTrace {
  const char *dir;
  rv_sim_retire_trace_t *history;
  size_t depth;
  size_t count;
  size_t oldest; // 缓冲区写满后，下次从这个位置覆盖。
};

bool insttrace_parse_depth(const char *text, size_t *depth) {
  uint64_t value;
  char *end;
  // 深度按条数算，乘上每条记录的大小后要在 PTRDIFF_MAX 以内。
  if (!isdigit((unsigned char)*text) || !parse_u64(text, 10, &end, &value) ||
      *end || value == 0 || value > PTRDIFF_MAX / sizeof(rv_sim_retire_trace_t))
    return false;
  *depth = (size_t)value;
  return true;
}

InstTrace *insttrace_open(const char *dir, size_t depth) {
  if (depth == 0) depth = DEFAULT_INSTTRACE_DEPTH;
  InstTrace *trace = malloc(sizeof(*trace));
  if (!trace) err(EXIT_FAILURE, "allocate insttrace");
  *trace = (InstTrace){.dir = dir, .depth = depth};
  trace->history = calloc(depth, sizeof(*trace->history));
  if (!trace->history) err(EXIT_FAILURE, "allocate insttrace history");
  return trace;
}

static void write_csv_asm(FILE *file, const char *text) {
  // 给反汇编加引号，操作数之间的逗号留在同一列。
  fputs(",\"", file);
  for (; *text; ++text) {
    if (*text == '"') fputc('"', file);
    fputc(*text == '\t' ? ' ' : *text, file);
  }
  fputs("\"\n", file);
}

static void write_retire_record(FILE *file, const rv_sim_retire_trace_t *retire) {
  fprintf(file, "%" PRIu64 ",0x%08" PRIx32 ",0x%08" PRIx32 ",%u",
          retire->instid, retire->pc, retire->instr, (unsigned)retire->skip_difftest);

  if (retire->gpr_we) {
    fprintf(file, ",x%u,0x%08" PRIx32,
            (unsigned)retire->gpr_waddr, retire->gpr_wdata);
  } else {
    fputs(",none,none", file);
  }

  if (retire->mem_op != RV_SIM_MEM_NONE) {
    fprintf(file, ",%s,%u,0x%08" PRIx32 ",0x%08" PRIx32,
            retire->mem_op == RV_SIM_MEM_WRITE ? "write" : "read",
            (unsigned)retire->mem_size, retire->mem_addr,
            retire->mem_data & retire_memory_mask(retire->mem_size));
  } else {
    fputs(",none,none,none,none", file);
  }

  if (retire->redirect_valid) {
    fprintf(file, ",0x%08" PRIx32, retire->redirect_target_pc);
  } else {
    fputs(",none", file);
  }

  fprintf(file, ",0x%08" PRIx32 ",0x%08" PRIx32 ",0x%08" PRIx32 ",0x%08" PRIx32 ",0x%08" PRIx32,
          retire->csr.mstatus, retire->csr.mtvec, retire->csr.mepc,
          retire->csr.mcause, retire->csr.mtval);
  char text[DISASM_TEXT_SIZE];
  disassemble(text, retire->pc, retire->instr);
  write_csv_asm(file, text);
}

void insttrace_record(InstTrace *trace, const rv_sim_retire_trace_t *retire) {
  if (trace->count < trace->depth) {
    trace->history[trace->count++] = *retire;
    return;
  }
  // 写满后用新记录覆盖最旧的一条，再把最旧位置往后挪一格。
  trace->history[trace->oldest] = *retire;
  if (++trace->oldest == trace->depth) trace->oldest = 0;
}

bool insttrace_close(InstTrace *trace) {
  const char *name = "runner-insttrace.csv";
  FILE *file = open_log_file(trace->dir, name, "w");
  fputs("instid,pc,instr,skip_difftest,gpr,gpr_data,mem,mem_size,mem_addr,mem_data,"
        "redirect,mstatus,mtvec,mepc,mcause,mtval,asm\n", file);

  // 缓冲区转过一圈以后，第 0 项未必最早，得从 oldest 开始写。
  // 退出时只反汇编仍留在缓冲区里的指令。
  size_t index = trace->oldest;
  for (size_t i = 0; i < trace->count; ++i) {
    write_retire_record(file, &trace->history[index]);
    if (++index == trace->depth) index = 0;
  }

  bool ok = close_log_file(file, name);
  free(trace->history);
  free(trace);
  return ok;
}
