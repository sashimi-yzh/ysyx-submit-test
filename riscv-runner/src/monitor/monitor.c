#include <monitor/monitor.h>
#include <monitor/sdb.h>
#include <utils/disasm.h>
#include <utils/log.h>

#include <err.h>
#include <stdlib.h>

#include "options.h"

static volatile sig_atomic_t interrupted;
static RunOptions options;
static LoadedModel dut, ref;

static void on_interrupt(int signo) {
  // 这里只记下 Ctrl+C。什么时候停、怎么收尾，由主流程处理。
  (void)signo;
  interrupted = 1;
}

static void install_interrupt_handler(void) {
  struct sigaction action = {.sa_handler = on_interrupt};
  // sa_flags 留为 0，让 Ctrl+C 能打断 SDB 的输入等待。
  sigemptyset(&action.sa_mask);
  sigaction(SIGINT, &action, NULL);
}

static void *load_image(const char *path, size_t *size) {
  FILE *file = fopen(path, "rb");
  if (!file) err(EXIT_FAILURE, "open image %s", path);
  // 先到文件末尾拿长度，再回到开头读整个裸镜像。
  if (fseek(file, 0, SEEK_END) != 0) err(EXIT_FAILURE, "seek image %s", path);
  long length = ftell(file);
  if (length < 0) err(EXIT_FAILURE, "size of image %s", path);
  if (fseek(file, 0, SEEK_SET) != 0) err(EXIT_FAILURE, "seek image %s", path);

  *size = (size_t)length;
  void *image = NULL;
  if (*size != 0) {
    image = malloc(*size);
    if (!image) err(EXIT_FAILURE, "allocate image %s", path);
    if (fread(image, 1, *size, file) != *size) {
      errx(EXIT_FAILURE, "cannot read image %s", path);
    }
  }
  fclose(file);
  return image;
}

static void free_options(void) {
  free(options.trace.mems);
  free(options.trace.regs);
}

MonitorStatus init_monitor(Runner *runner, int argc, char *argv[]) {
  interrupted = 0;
  install_interrupt_handler();

  options = (RunOptions){
      .log_dir = "logs",
  };
  ParseStatus parsed = parse_options(argc, argv, &options);
  if (parsed != OPTIONS_OK) {
    print_usage(argv[0]);
    free_options();
    return parsed == OPTIONS_HELP ? MONITOR_HELP : MONITOR_BAD_ARGS;
  }

  init_log(options.log_dir);
  init_disasm();
  size_t image_size;
  void *image = load_image(options.image_path, &image_size);

  // DUT 和 REF 都用同一份镜像启动，后面才能逐条比较。
  model_open(&dut, options.log_dir, options.dut_path, RV_SIM_ROLE_DUT, image, image_size);
  if (options.ref_path) {
    model_open(&ref, options.log_dir, options.ref_path, RV_SIM_ROLE_REF, image, image_size);
  }
  // 模型创建时已经复制了镜像，这份临时缓冲区可以释放了。
  free(image);
  TraceOutputs *trace = trace_open(options.log_dir, &options.trace, &dut);

  // SDL 初始化可能换掉 SIGINT 的处理函数。等模型建好后重新设一次。
  install_interrupt_handler();
  if (!options.enable_sdb) sdb_set_batch_mode();

  *runner = (Runner){
      .dut = &dut,
      .ref = options.ref_path ? &ref : NULL,
      .trace = trace,
      .interrupt = &interrupted,
      .status = TEST_RUNNING,
  };
  return MONITOR_READY;
}

int close_monitor(Runner *runner) {
  TestStatus status = runner->status;
  if (!trace_close(runner->trace) && status == TEST_PASS) status = TEST_FAIL;
  if (runner->ref) model_close(runner->ref);
  model_close(&dut);
  close_disasm();
  close_log();
  free_options();
  return status;
}
