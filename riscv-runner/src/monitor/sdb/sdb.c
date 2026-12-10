#include <monitor/sdb.h>
#include <utils/disasm.h>
#include <utils/host.h>

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "expr.h"
#include "watchpoint.h"

static bool batch_mode;

static void cmd_help(Runner *runner, const char *args);

static bool parse_number(const char *text, uint64_t *value) {
  char *end;
  return parse_u64(text, 0, &end, value) && *end == '\0';
}

static void cmd_c(Runner *runner, const char *args) {
  if (*args) puts("usage: c");
  else cpu_exec(runner, UINT64_MAX);
}

static void cmd_q(Runner *runner, const char *args) {
  if (*args) puts("usage: q");
  else runner_quit(runner, "quit from debugger");
}

static void step_command(Runner *runner, const char *args, const char *command) {
  uint64_t count = 1;
  if (*args && !parse_number(args, &count)) {
    printf("usage: %s [N]\n", command);
    return;
  }
  cpu_exec(runner, count);
}

static void cmd_si(Runner *runner, const char *args) {
  step_command(runner, args, "si");
}

static void cmd_n(Runner *runner, const char *args) {
  step_command(runner, args, "n");
}

static void print_registers(const LoadedModel *dut) {
  uint64_t value;
  if (model_read_register(dut, RV_SIM_REG_PC, 0, &value) != 0) {
    puts("failed to read pc");
    return;
  }
  printf("pc  0x%08" PRIx32 "\n", (uint32_t)value);

  // RV32E 只有 x0 到 x15，试读 x16 时就会停下来。
  for (uint32_t i = 0; i < 32; ++i) {
    if (model_read_register(dut, RV_SIM_REG_GPR, i, &value) != 0) break;
    printf("x%-2" PRIu32 " 0x%08" PRIx32 "%c", i, (uint32_t)value,
           (i + 1) % 4 == 0 ? '\n' : ' ');
  }
}

static void print_state(const Runner *runner) {
  // info s 看上一条退休记录，info r 才直接读寄存器。
  printf("state   %s\n", runner->has_retire ? "RUNNING" : "READY");
  if (!runner->has_retire) {
    puts("instid  unavailable");
    puts("last retire unavailable");
    return;
  }

  const rv_sim_retire_trace_t *retire = &runner->last_retire;
  printf("instid  %" PRIu64 "\n", retire->instid);
  char text[DISASM_TEXT_SIZE];
  disassemble(text, retire->pc, retire->instr);
  printf("instr   pc=0x%08" PRIx32 " instr=0x%08" PRIx32 " asm=%s\n",
         retire->pc, retire->instr, text);
  if (retire->gpr_we) {
    printf("gpr     x%u <- 0x%08" PRIx32 "\n",
           (unsigned)retire->gpr_waddr, retire->gpr_wdata);
  } else {
    puts("gpr     none");
  }

  if (retire->mem_op != RV_SIM_MEM_NONE) {
    bool write = retire->mem_op == RV_SIM_MEM_WRITE;
    printf("memory  %s size=%u addr=0x%08" PRIx32 " %s 0x%08" PRIx32 "\n",
           write ? "write" : "read", (unsigned)retire->mem_size, retire->mem_addr,
           write ? "<-" : "->", retire->mem_data & retire_memory_mask(retire->mem_size));
  } else {
    puts("memory  none");
  }
  printf("csr     mstatus=0x%08" PRIx32 " mtvec=0x%08" PRIx32
         " mepc=0x%08" PRIx32 " mcause=0x%08" PRIx32 " mtval=0x%08" PRIx32 "\n",
         retire->csr.mstatus, retire->csr.mtvec, retire->csr.mepc,
         retire->csr.mcause, retire->csr.mtval);
}

static void cmd_info(Runner *runner, const char *args) {
  if (strcmp(args, "r") == 0) print_registers(runner->dut);
  else if (strcmp(args, "s") == 0) print_state(runner);
  else if (strcmp(args, "w") == 0) watchpoint_print();
  else puts("usage: info r|s|w");
}

static void print_memory(const LoadedModel *dut, uint64_t address, uint64_t count) {
  // x 的次数按 32 位字算，每读一项就往后走 4 个字节。
  for (uint64_t i = 0; i < count; ++i) {
    if (i > (UINT64_MAX - address) / sizeof(uint32_t)) {
      puts("memory range overflows address space");
      return;
    }
    uint64_t current = address + i * sizeof(uint32_t);
    uint8_t bytes[4];
    int rc = model_read_memory(dut, current, bytes, sizeof(bytes));
    if (rc == ENOSYS) {
      puts("model does not support memory reads");
      return;
    }
    if (rc != 0) {
      printf("failed to read memory at 0x%016" PRIx64 "\n", current);
      return;
    }
    printf("0x%016" PRIx64 ": 0x%08" PRIx32 "\n", current, read_le(bytes, sizeof(bytes)));
  }
}

static void cmd_x(Runner *runner, const char *args) {
  uint64_t count, address;
  char *end;
  if (!parse_u64(args, 0, &end, &count) || !isspace((unsigned char)*end) ||
      !parse_number(end, &address)) {
    puts("usage: x N ADDR");
    return;
  }
  print_memory(runner->dut, address, count);
}

static void cmd_p(Runner *runner, const char *args) {
  ExprResult result;
  if (expr_eval(args, runner->dut, &result)) {
    printf("0x%08" PRIx32 " (%" PRIu32 ")\n", result.value, result.value);
  } else {
    puts(result.error);
  }
}

static void cmd_w(Runner *runner, const char *args) {
  if (!*args) puts("usage: w EXPR");
  else watchpoint_add(runner->dut, args);
}

static void cmd_d(Runner *runner, const char *args) {
  (void)runner;
  uint64_t id;
  if (!parse_number(args, &id)) puts("usage: d ID");
  else watchpoint_delete(id);
}

static const struct {
  const char *name;
  const char *help;
  void (*handler)(Runner *, const char *);
} cmd_table[] = {
    {"help", "help        show this message", cmd_help},
    {"c", "c           continue execution", cmd_c},
    {"q", "q           quit runner", cmd_q},
    {"si", "si [N]      execute one or N instructions", cmd_si},
    {"n", "n [N]       alias of si", cmd_n},
    {"info", "info r      print pc and general registers\n"
             "  info s      print runner state and last retire details\n"
             "  info w      list expression watchpoints", cmd_info},
    {"x", "x N ADDR    read N 32-bit words from memory", cmd_x},
    {"p", "p EXPR      evaluate an RV32 expression", cmd_p},
    {"w", "w EXPR      stop when an RV32 expression changes", cmd_w},
    {"d", "d ID        delete a watchpoint", cmd_d},
};

#define NR_CMD (sizeof(cmd_table) / sizeof(cmd_table[0]))

static void cmd_help(Runner *runner, const char *args) {
  (void)runner;
  (void)args;
  puts("Commands:");
  for (size_t i = 0; i < NR_CMD; ++i) {
    printf("  %s\n", cmd_table[i].help);
  }
}

static char *skip_space(char *line) {
  while (isspace((unsigned char)*line)) ++line;
  return line;
}

static void run_command(Runner *runner, char *line) {
  char *command = skip_space(line);
  if (!*command) return;

  char *end = command + strlen(command);
  while (isspace((unsigned char)end[-1])) --end;
  *end = '\0';

  // 只拆开命令和参数。像 w $pc + 4 这样的表达式得整段交给 w。
  char *args = command;
  while (*args && !isspace((unsigned char)*args)) ++args;
  if (*args) {
    *args++ = '\0';
    args = skip_space(args);
  }

  for (size_t i = 0; i < NR_CMD; ++i) {
    if (strcmp(command, cmd_table[i].name) == 0) {
      cmd_table[i].handler(runner, args);
      return;
    }
  }
  printf("unknown command '%s'\n", command);
}

void sdb_set_batch_mode(void) {
  batch_mode = true;
}

void sdb_mainloop(Runner *runner) {
  // 批处理相当于启动后直接执行 c。
  if (batch_mode) {
    cmd_c(runner, "");
    return;
  }

  char *line = NULL;
  size_t capacity = 0;

  cmd_help(runner, "");
  while (runner->status == TEST_RUNNING) {
    if (*runner->interrupt) {
      runner_quit(runner, "interrupted by user");
      break;
    }

    fputs("(runner) ", stdout);
    fflush(stdout);
    // 输入可能被 Ctrl+C 打断，也可能是脚本已经读完。
    if (getline(&line, &capacity, stdin) < 0 || *runner->interrupt) {
      runner_quit(runner, *runner->interrupt ? "interrupted by user" : "debugger input closed");
      break;
    }
    run_command(runner, line);
  }
  free(line);
  watchpoint_clear();
}
