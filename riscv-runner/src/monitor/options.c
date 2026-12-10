#include "options.h"

#include <err.h>
#include <getopt.h>
#include <stdio.h>
#include <string.h>

#include <trace/insttrace.h>
#include <utils/host.h>

// 短选项直接返回字符，例如 'h'。长选项从 256 开始单独编号。
enum {
  OPT_DUT = 256,
  OPT_IMAGE,
  OPT_REF,
  OPT_SDB,
  OPT_LOG_DIR,
  OPT_INSTTRACE,
  OPT_INSTTRACE_BIN,
  OPT_INSTTRACE_DEPTH,
  OPT_REGTRACE,
  OPT_MEMTRACE,
  OPT_FUNTRACE,
  OPT_EXCTRACE,
};

static bool parse_switch(const char *text, bool *enabled) {
  static const struct {
    const char *name;
    bool enabled;
  } values[] = {
      {"1", true}, {"y", true}, {"yes", true}, {"true", true}, {"on", true},
      {"0", false}, {"n", false}, {"no", false}, {"false", false}, {"off", false},
  };

  // 只写 --sdb 这样的开关就算开启，也可以用 --sdb=off 显式关闭。
  if (!text) {
    *enabled = true;
    return true;
  }
  for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
    if (strcmp(text, values[i].name) == 0) {
      *enabled = values[i].enabled;
      return true;
    }
  }
  return false;
}

static bool parse_register(const char *text, TraceRegisterTarget *target) {
  // 跟踪 pc 时输出变化后的 PC，也就是该指令退休后的下一条地址。
  if (strcmp(text, "pc") == 0) {
    *target = (TraceRegisterTarget){.name = text, .kind = RV_SIM_REG_PC};
    return true;
  }

  uint64_t index;
  char *end;
  if (*text != 'x' || !isdigit((unsigned char)text[1]) ||
      !parse_u64(text + 1, 10, &end, &index) || *end || index >= 32) {
    return false;
  }
  *target = (TraceRegisterTarget){text, RV_SIM_REG_GPR, (uint32_t)index};
  return true;
}

// --memtrace=ADDR[,N] 从 ADDR 开始跟踪 N 个字节，省略 N 时只跟踪一个字节。
static bool parse_memory(const char *text, TraceMemoryTarget *target) {
  uint64_t address, size = 1;
  char *end;
  if (!parse_u64(text, 0, &end, &address)) return false;
  if (*end == ',' && (!parse_u64(end + 1, 0, &end, &size) || size == 0)) {
    return false;
  }
  if (*end) return false;

  *target = (TraceMemoryTarget){.begin = address, .end = address + size};
  return true;
}

static ParseStatus invalid_option(const char *option, const char *value) {
  fprintf(stderr, "invalid %s: %s\n", option, value);
  return OPTIONS_ERROR;
}

void print_usage(const char *program) {
  printf(
      "Usage: %s --dut DUT_SO --image IMAGE [OPTION...]\n\n"
      "Required:\n"
      "  --dut=PATH             DUT shared object\n"
      "  --image=PATH           raw image file\n\n"
      "Options:\n"
      "  --ref=PATH             enable DiffTest with reference shared object\n"
      "  --log-dir=DIR          unified log/artifact directory, default logs\n"
      "  --sdb[=BOOL]           enter simple debugger\n"
      "  --insttrace[=BOOL]     write recent DUT retire records to runner-insttrace.csv on exit\n"
      "  --insttrace-depth=N    number of retire records to keep (default %d)\n"
      "  --insttrace-bin[=BOOL] write the binary instruction stream to runner-insttrace.bin\n"
      "  --memtrace=ADDR[,N]    trace retired accesses touching N bytes in runner-memtrace.log (repeatable)\n"
      "  --regtrace=REG        trace retired instructions that change PC/GPR values in runner-regtrace.log (repeatable)\n"
      "  --funtrace=ELF        trace function calls and returns in runner-funtrace.log\n"
      "  --exctrace[=BOOL]      trace traps and returns in runner-exctrace.log\n"
      "  -h, --help             show this help\n",
      program, DEFAULT_INSTTRACE_DEPTH);
}

ParseStatus parse_options(int argc, char **argv, RunOptions *options) {
  static const struct option table[] = {
      {"dut", required_argument, NULL, OPT_DUT},
      {"image", required_argument, NULL, OPT_IMAGE},
      {"ref", required_argument, NULL, OPT_REF},
      {"log-dir", required_argument, NULL, OPT_LOG_DIR},
      {"sdb", optional_argument, NULL, OPT_SDB},
      {"insttrace", optional_argument, NULL, OPT_INSTTRACE},
      {"insttrace-bin", optional_argument, NULL, OPT_INSTTRACE_BIN},
      {"insttrace-depth", required_argument, NULL, OPT_INSTTRACE_DEPTH},
      {"memtrace", required_argument, NULL, OPT_MEMTRACE},
      {"regtrace", required_argument, NULL, OPT_REGTRACE},
      {"funtrace", required_argument, NULL, OPT_FUNTRACE},
      {"exctrace", optional_argument, NULL, OPT_EXCTRACE},
      {"help", no_argument, NULL, 'h'},
      {0},
  };

  // --regtrace 和 --memtrace 可以重复用。有目标时才分配数组。
  // 每个目标至少占用一个命令行参数，按 argc 分配就够了。
  TraceOptions *trace = &options->trace;
  int opt;
  while ((opt = getopt_long(argc, argv, "h", table, NULL)) != -1) {
    switch (opt) {
      case OPT_DUT: options->dut_path = optarg; break;
      case OPT_IMAGE: options->image_path = optarg; break;
      case OPT_REF:
        // 省略 --ref 就只跑 DUT。写了 --ref 就要把模型路径也给出来。
        if (!*optarg) {
          fprintf(stderr, "--ref path cannot be empty\n");
          return OPTIONS_ERROR;
        }
        options->ref_path = optarg;
        break;
      case OPT_LOG_DIR: options->log_dir = optarg; break;
      case OPT_SDB:
        if (!parse_switch(optarg, &options->enable_sdb)) {
          return invalid_option("--sdb value", optarg);
        }
        break;
      case OPT_INSTTRACE:
        if (!parse_switch(optarg, &trace->enable_insttrace)) {
          return invalid_option("--insttrace value", optarg);
        }
        break;
      case OPT_INSTTRACE_BIN:
        if (!parse_switch(optarg, &trace->enable_insttrace_bin)) {
          return invalid_option("--insttrace-bin value", optarg);
        }
        break;
      case OPT_INSTTRACE_DEPTH:
        if (!insttrace_parse_depth(optarg, &trace->insttrace_depth)) {
          return invalid_option("--insttrace-depth", optarg);
        }
        break;
      case OPT_REGTRACE: {
        TraceRegisterTarget target;
        if (!parse_register(optarg, &target)) {
          return invalid_option("--regtrace target", optarg);
        }
        if (!trace->regs) {
          trace->regs = calloc(argc, sizeof(*trace->regs));
          if (!trace->regs) err(EXIT_FAILURE, "allocate register trace targets");
        }
        trace->regs[trace->reg_count++] = target;
        break;
      }
      case OPT_MEMTRACE: {
        TraceMemoryTarget target;
        if (!parse_memory(optarg, &target)) {
          return invalid_option("--memtrace target", optarg);
        }
        if (!trace->mems) {
          trace->mems = calloc(argc, sizeof(*trace->mems));
          if (!trace->mems) err(EXIT_FAILURE, "allocate memory trace targets");
        }
        trace->mems[trace->mem_count++] = target;
        break;
      }
      case OPT_FUNTRACE:
        trace->funtrace_elf = optarg;
        break;
      case OPT_EXCTRACE:
        if (!parse_switch(optarg, &trace->enable_exctrace)) {
          return invalid_option("--exctrace value", optarg);
        }
        break;
      case 'h': return OPTIONS_HELP;
      default: return OPTIONS_ERROR;
    }
  }

  // 镜像路径通过 --image 传入，命令末尾没有额外的位置参数。
  if (optind < argc) {
    fprintf(stderr, "unexpected positional argument: %s\n", argv[optind]);
    return OPTIONS_ERROR;
  }
  if (!options->dut_path || !*options->dut_path) {
    fprintf(stderr, "missing required option --dut\n");
    return OPTIONS_ERROR;
  }
  if (!options->image_path || !*options->image_path) {
    fprintf(stderr, "missing required option --image\n");
    return OPTIONS_ERROR;
  }
  if (!*options->log_dir) {
    fprintf(stderr, "--log-dir cannot be empty\n");
    return OPTIONS_ERROR;
  }
  return OPTIONS_OK;
}
