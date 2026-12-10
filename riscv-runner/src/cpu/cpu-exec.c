#include <cpu/cpu.h>
#include <monitor/sdb.h>
#include <utils/log.h>

#include <errno.h>

#include "difftest.h"
#include "result_report.h"

#define RV32_EBREAK 0x00100073u
enum { REG_A0 = 10 };

static void finish(Runner *runner, TestStatus status, const char *reason,
                   const DifftestFailure *failure) {
  runner->status = status;
  log_test_result(runner, reason, failure);
}

void runner_quit(Runner *runner, const char *reason) {
  finish(runner, TEST_INTERRUPTED, reason, NULL);
}

static void finish_ebreak(Runner *runner) {
  LoadedModel *dut = runner->dut;
  uint64_t a0;
  int rc = model_read_register(dut, RV_SIM_REG_GPR, REG_A0, &a0);
  if (rc != 0) {
    runner_log(true, "%s: rv_sim_read_register failed for a0: rc=%d\n", dut->path, rc);
    finish(runner, TEST_FAIL, "DUT register read error", NULL);
  } else if (a0 == 0) {
    finish(runner, TEST_PASS, "program ended with a0=0", NULL);
  } else {
    finish(runner, TEST_FAIL, "program aborted with nonzero a0", NULL);
  }
}

static void exec_once(Runner *runner) {
  // 两条指令之间收到 Ctrl+C，可以直接退出。
  if (*runner->interrupt) {
    runner_quit(runner, "interrupted by user");
    return;
  }

  LoadedModel *dut = runner->dut;
  rv_sim_retire_trace_t retire;
  // 周期由 DUT 自己推进。对 runner 来说，一步就是一条指令退休。
  int rc = dut->execute_instruction(dut->instance, &retire);
  if (rc == ECANCELED) {
    runner_quit(runner, "DUT requested quit");
    return;
  }
  if (rc != 0) {
    runner_log(true, "%s: rv_sim_execute_instruction failed: rc=%d\n", dut->path, rc);
    finish(runner, TEST_FAIL, "DUT execution error", NULL);
    return;
  }

  // 先记录 DUT 的退休历史、调用和异常，差分失败时也能回看这一条。
  runner->last_retire = retire;
  runner->has_retire = true;
  trace_record_before_difftest(runner->trace, &retire);

  if (runner->ref) {
    DifftestFailure failure = {0};
    if (!difftest_step(runner->ref, &retire, &failure)) {
      finish(runner, TEST_FAIL, failure.reason, &failure);
      return;
    }
  }

  // 有 REF 时，先完成差分或同步，再写二进制指令流和过滤日志。
  if (!trace_record_after_difftest(runner->trace, &retire, dut)) {
    finish(runner, TEST_FAIL, "insttrace-bin error", NULL);
    return;
  }

  // AM 用 EBREAK 结束程序，a0 为 0 表示通过。
  if (retire.instr == RV32_EBREAK) {
    finish_ebreak(runner);
  } else if (*runner->interrupt) {
    runner_quit(runner, "interrupted by user");
  }
}

void cpu_exec(Runner *runner, uint64_t count) {
  for (; count > 0 && runner->status == TEST_RUNNING; --count) {
    exec_once(runner);
    // 观察点看到的是整条指令执行完后的状态。
    if (runner->status == TEST_RUNNING && watchpoint_check(runner->dut)) break;
  }
}
