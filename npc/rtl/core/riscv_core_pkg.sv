// 定义 RV32I/RV32E 配置、指令控制枚举和流水级共享载荷。
`ifndef RISCV_CORE_RVE
`define RISCV_CORE_RVE 1
`endif

package riscv_core_pkg;
  localparam bit Rve = `RISCV_CORE_RVE;
  localparam int unsigned GprCount = Rve ? 16 : 32;

  parameter int unsigned XLen = 32;
  typedef logic [XLen-1:0] word_t;

  parameter int unsigned ILen = 32;
  parameter int unsigned RegAddrW = 5;

  localparam logic [RegAddrW-1:0] ZeroReg = {RegAddrW{1'b0}};

  typedef logic [ILen-1:0] instr_t;
  typedef logic [XLen-1:0] pc_t;
  typedef logic [RegAddrW-1:0] reg_addr_t;

  // BTB 只保存部分 PC 与目标地址，以较小表项换取预测覆盖率。
  parameter int unsigned BtbSetCount = 2;
  parameter int unsigned BtbWayCount = 1;
  parameter int unsigned BtbPcWidth = 8;
  parameter int unsigned BtbTargetWidth = 12;
  parameter int unsigned BhtEntryCount = 4;

  typedef logic [BtbPcWidth-1:0] btb_tag_t;

  typedef logic [BtbTargetWidth-1:1] btb_target_t;
  typedef struct packed {
    logic taken;
    btb_target_t target;
  } branch_prediction_payload_t;

  // 由当前 PC 的高位和 BTB 保存的低位恢复预测目标。
  function automatic pc_t btb_target_pc(input pc_t pc, input btb_target_t target);
    pc_t result;
    result = pc;
    result[BtbTargetWidth-1:0] = {target, 1'b0};
    return result;
  endfunction

  typedef enum logic [1:0] {
    MEM_SIZE_BYTE = 2'd0,
    MEM_SIZE_HALF = 2'd1,
    MEM_SIZE_WORD = 2'd2
  } mem_size_e;

  typedef enum logic [6:0] {
    OPC_LOAD = 7'b0000011,
    OPC_MISC_MEM = 7'b0001111,
    OPC_OP_IMM = 7'b0010011,
    OPC_AUIPC = 7'b0010111,
    OPC_STORE = 7'b0100011,
    OPC_OP = 7'b0110011,
    OPC_LUI = 7'b0110111,
    OPC_BRANCH = 7'b1100011,
    OPC_JALR = 7'b1100111,
    OPC_JAL = 7'b1101111,
    OPC_SYSTEM = 7'b1110011
  } opcode_e;

  typedef logic [2:0] funct3_t;
  typedef logic [6:0] funct7_t;

  typedef enum logic [3:0] {
    ALU_ADD = 4'h0,
    ALU_SLL = 4'h1,
    ALU_SLT = 4'h2,
    ALU_SLTU = 4'h3,
    ALU_XOR = 4'h4,
    ALU_SRL = 4'h5,
    ALU_OR = 4'h6,
    ALU_AND = 4'h7,
    ALU_SUB = 4'h8,
    ALU_PASS_A = 4'h9,
    ALU_PASS_B = 4'ha,
    ALU_SRA = 4'hd
  } alu_op_e;

  typedef enum logic {
    OP_B_RS2,
    OP_B_IMM
  } op_b_sel_e;

  typedef enum logic [3:0] {
    BR_NONE,
    BR_JAL,
    BR_JALR,
    BR_BEQ,
    BR_BNE,
    BR_BLT,
    BR_BGE,
    BR_BLTU,
    BR_BGEU
  } branch_op_e;

  typedef enum logic [1:0] {
    MEM_NONE,
    MEM_LOAD,
    MEM_STORE
  } mem_cmd_e;

  typedef logic [11:0] csr_addr_t;

  typedef enum logic [1:0] {
    CSR_NONE,
    CSR_RW,
    CSR_RS,
    CSR_RC
  } csr_cmd_e;

  typedef enum logic [1:0] {
    SYS_NONE,
    SYS_ECALL,
    SYS_EBREAK
  } system_op_e;

  typedef enum logic [1:0] {
    COMMIT_NORMAL,
    COMMIT_TRAP,
    COMMIT_MRET,
    COMMIT_FENCE_I
  } commit_kind_e;

  typedef enum logic [3:0] {
    EXC_INST_ADDR_MISALIGNED = 4'd0,
    EXC_INST_ACCESS_FAULT = 4'd1,
    EXC_ILLEGAL_INSTR = 4'd2,
    EXC_BREAKPOINT = 4'd3,
    EXC_LOAD_ADDR_MISALIGNED = 4'd4,
    EXC_LOAD_ACCESS_FAULT = 4'd5,
    EXC_STORE_ADDR_MISALIGNED = 4'd6,
    EXC_STORE_ACCESS_FAULT = 4'd7,
    EXC_ECALL_M = 4'd11
  } exception_cause_e;

  localparam csr_addr_t CsrMstatus = 12'h300;
  localparam csr_addr_t CsrMtvec = 12'h305;
  localparam csr_addr_t CsrMepc = 12'h341;
  localparam csr_addr_t CsrMcause = 12'h342;
  localparam csr_addr_t CsrMtval = 12'h343;
  localparam csr_addr_t CsrMvendorid = 12'hf11;
  localparam csr_addr_t CsrMarchid = 12'hf12;

  typedef enum logic [2:0] {
    CSR_IDX_INVALID,
    CSR_IDX_MSTATUS,
    CSR_IDX_MTVEC,
    CSR_IDX_MEPC,
    CSR_IDX_MCAUSE,
    CSR_IDX_MTVAL,
    CSR_IDX_MVENDORID,
    CSR_IDX_MARCHID
  } csr_index_e;

  // 将十二位架构 CSR 地址映射为内部索引，未实现的地址标记为无效。
  function automatic csr_index_e csr_index(input csr_addr_t addr);
    case (addr)
      CsrMstatus: return CSR_IDX_MSTATUS;
      CsrMtvec: return CSR_IDX_MTVEC;
      CsrMepc: return CSR_IDX_MEPC;
      CsrMcause: return CSR_IDX_MCAUSE;
      CsrMtval: return CSR_IDX_MTVAL;
      CsrMvendorid: return CSR_IDX_MVENDORID;
      CsrMarchid: return CSR_IDX_MARCHID;
      default: return CSR_IDX_INVALID;
    endcase
  endfunction

  typedef struct packed {
    csr_cmd_e cmd;
    csr_index_e index;
    logic write;
  } csr_op_payload_t;

  typedef struct packed {
    reg_addr_t rd_addr;
    word_t wdata;
  } gpr_write_payload_t;

  typedef struct packed {
    pc_t  target_pc;

    logic imem_invalidate;
  } redirect_payload_t;

  typedef struct packed {
    btb_tag_t tag;
    btb_target_t target;
    logic is_jal;
    logic taken;
  } branch_update_payload_t;

  typedef struct packed {
    reg_addr_t rs1_addr;
    reg_addr_t rs2_addr;
    logic rs1_used;
    logic rs2_used;
  } reg_addr_payload_t;

  typedef struct packed {
    word_t rs1_value;
    word_t rs2_value;
    word_t imm;
  } exec_data_payload_t;

  typedef struct packed {
    alu_op_e alu_op;
    logic link_pc4;
    logic op_a_is_pc;
    op_b_sel_e op_b_sel;
    branch_op_e branch_op;
    mem_cmd_e mem_cmd;
    mem_size_e mem_size;
    logic mem_sign_ext;
  } execute_ctrl_payload_t;

  typedef struct packed {
    logic valid;
    exception_cause_e cause;
  } exception_payload_t;

  typedef struct packed {
    logic valid;
    logic write;
    mem_size_e size;
    logic sign_ext;
    word_t wdata;
  } mem_req_payload_t;

  typedef struct packed {
    logic write;
    logic ready;
    reg_addr_t addr;
  } gpr_dest_t;

  typedef struct packed {
    word_t mstatus;
    word_t mtvec;
    word_t mepc;
    word_t mcause;
    word_t mtval;
  } csr_state_payload_t;

  typedef struct packed {
    logic is_mret;
    logic fence_i;
    csr_op_payload_t csr;
  } commit_ctrl_payload_t;

  // 提交动作按异常、MRET、FENCE.I 的优先级判定。
  function automatic commit_kind_e classify_commit(
      input logic exception_valid, input commit_ctrl_payload_t control);
    if (exception_valid) return COMMIT_TRAP;
    if (control.is_mret) return COMMIT_MRET;
    if (control.fence_i) return COMMIT_FENCE_I;
    return COMMIT_NORMAL;
  endfunction

  typedef struct packed {
    reg_addr_payload_t reg_addr;
    gpr_dest_t gpr;
    execute_ctrl_payload_t ctrl;
    commit_ctrl_payload_t commit;
    system_op_e system_op;
    logic illegal;
  } decode_result_t;

  typedef struct packed {
    pc_t pc;
    instr_t instr;

    branch_prediction_payload_t prediction;
  } instruction_meta_payload_t;

  typedef enum logic [1:0] {
    CSR_COMMIT_NONE,
    CSR_COMMIT_WRITE,
    CSR_COMMIT_TRAP,
    CSR_COMMIT_MRET
  } csr_commit_op_e;

  typedef struct packed {
    csr_commit_op_e op;
    csr_index_e index;
    word_t wdata;
    word_t trap_epc;
    exception_cause_e trap_cause;
    word_t trap_tval;
  } csr_commit_payload_t;

  typedef struct packed {
    pc_t pc;
    gpr_dest_t gpr;
    word_t value;
    exception_payload_t exception;
    commit_ctrl_payload_t commit;
  } commit_context_payload_t;

  typedef struct packed {
    instruction_meta_payload_t meta;
    exception_payload_t exception;
  } if_id_payload_t;

  typedef struct packed {
    pc_t pc;
    gpr_dest_t gpr;
    branch_prediction_payload_t prediction;

    exec_data_payload_t exec_data;
    execute_ctrl_payload_t ctrl;
    commit_ctrl_payload_t commit;
    exception_payload_t exception;
  } id_ex_payload_t;

  typedef struct packed {
    commit_context_payload_t commit_ctx;
    mem_req_payload_t mem_req;
  } ex_mem_payload_t;

  // 写回直接使用访存级整理后的提交上下文。
  typedef commit_context_payload_t mem_wb_payload_t;

endpackage
