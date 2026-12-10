#ifndef RISCV_INSTTRACE_BIN_H
#define RISCV_INSTTRACE_BIN_H

// 离线退休指令轨迹从文件开头连续存放记录，整数采用小端序，字段紧密排列。
// 每条记录（26 字节）包含 uint64 instid、uint32 pc、uint32 instr、
//   uint32 next_pc、uint32 target、uint8 kind、uint8 taken。
// next_pc 是架构上的下一条 PC，包含异常改道。instid 是模型分配的标识。
// 条件分支和 JAL 的 target 按指令解码，条件分支未跳转时仍记录编码目标。
// JALR 的 target 取 next_pc，JAL 和 JALR 的 taken 恒为 1。
// 控制流分类假定指令使用有效的 GPR 编号。kind 为 NONE 时，target 和 taken 均为零。
#define RV_INSTTRACE_RECORD_SIZE 26u

#define RV_INSTTRACE_KIND_NONE 0u
#define RV_INSTTRACE_KIND_BRANCH 1u
#define RV_INSTTRACE_KIND_JAL 2u
#define RV_INSTTRACE_KIND_JALR 3u

#endif
