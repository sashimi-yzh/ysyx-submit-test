#include "trace_internal.h"

#include <utils/host.h>
#include <utils/log.h>
#include "riscv_insttrace_bin.h"

static const char filename[] = "runner-insttrace.bin";

FILE *insttrace_bin_open(const char *dir) {
  return open_log_file(dir, filename, "wb");
}

typedef struct {
  uint32_t next_pc;
  uint32_t target;
  uint8_t kind;
  bool taken;
} ControlFlow;

static bool branch_taken(const LoadedModel *dut, uint32_t instr, bool *taken) {
  uint32_t rs1 = (instr >> 15) & 31u;
  uint32_t rs2 = (instr >> 20) & 31u;
  // x0 永远是 0，只有其他寄存器需要向模型读取。
  uint64_t lhs = 0, rhs = 0;
  if ((rs1 && model_read_register(dut, RV_SIM_REG_GPR, rs1, &lhs) != 0) ||
      (rs2 && model_read_register(dut, RV_SIM_REG_GPR, rs2, &rhs) != 0)) {
    runner_log(true, "insttrace-bin needs GPR debug reads for a branch to PC+4\n");
    return false;
  }

  uint32_t a = (uint32_t)lhs;
  uint32_t b = (uint32_t)rhs;
  switch ((instr >> 12) & 7u) {
    case 0: *taken = a == b; break;
    case 1: *taken = a != b; break;
    case 4: *taken = (int32_t)a < (int32_t)b; break;
    case 5: *taken = (int32_t)a >= (int32_t)b; break;
    case 6: *taken = a < b; break;
    case 7: *taken = a >= b; break;
  }
  return true;
}

static bool decode_control_flow(const LoadedModel *dut,
                                const rv_sim_retire_trace_t *retire,
                                ControlFlow *flow) {
  uint32_t instr = retire->instr;
  uint32_t opcode = instr & 0x7fu;
  uint32_t funct3 = (instr >> 12) & 7u;

  if (opcode == 0x6fu) {
    // JAL 的偏移量分散在几段指令位里，拼好后再做符号扩展。
    uint32_t offset = ((instr >> 31) << 20) | (((instr >> 12) & 0xffu) << 12) |
                      (((instr >> 20) & 1u) << 11) | (((instr >> 21) & 0x3ffu) << 1);
    if (offset & 0x100000u) offset |= 0xffe00000u;
    flow->kind = RV_INSTTRACE_KIND_JAL;
    flow->target = retire->pc + offset;
    flow->taken = true;
  } else if (opcode == 0x67u && funct3 == 0) {
    // JALR 的源寄存器可能被这条指令自己写掉，所以直接取退休后的下一 PC。
    flow->kind = RV_INSTTRACE_KIND_JALR;
    flow->target = flow->next_pc;
    flow->taken = true;
  } else if (opcode == 0x63u && funct3 != 2 && funct3 != 3) {
    uint32_t offset = ((instr >> 31) << 12) | (((instr >> 7) & 1u) << 11) |
                      (((instr >> 25) & 0x3fu) << 5) | (((instr >> 8) & 0xfu) << 1);
    if (offset & 0x1000u) offset |= 0xffffe000u;
    flow->kind = RV_INSTTRACE_KIND_BRANCH;
    flow->target = retire->pc + offset;
    flow->taken = retire->redirect_valid && retire->redirect_target_pc == flow->target;
    // 目标恰好是 PC+4 时，光看下一 PC 分不出跳没跳，再用寄存器值判断。
    if (flow->target == retire->pc + 4u && !retire->redirect_valid) {
      return branch_taken(dut, instr, &flow->taken);
    }
  }
  return true;
}

bool insttrace_bin_record(FILE *file, const rv_sim_retire_trace_t *retire, const LoadedModel *dut) {
  ControlFlow flow = {
      .next_pc = retire_next_pc(retire),
  };
  if (!decode_control_flow(dut, retire, &flow)) return false;

  // 每个字段都按小端字节序写到固定位置，一条记录正好 26 字节。
  uint8_t bytes[RV_INSTTRACE_RECORD_SIZE];
  write_le(bytes, 8, retire->instid);
  write_le(bytes + 8, 4, retire->pc);
  write_le(bytes + 12, 4, retire->instr);
  write_le(bytes + 16, 4, flow.next_pc);
  write_le(bytes + 20, 4, flow.target);
  bytes[24] = flow.kind;
  bytes[25] = flow.taken;
  fwrite(bytes, 1, sizeof(bytes), file);
  return true;
}

bool insttrace_bin_close(FILE *file) {
  return close_log_file(file, filename);
}
