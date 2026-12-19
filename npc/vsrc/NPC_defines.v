`ifndef ysyx_25110284_NPC_DEFINES_V
`define ysyx_25110284_NPC_DEFINES_V

// 综合工具可能不定义任何宏。只在已知仿真器中启用仿真接口。
`ifndef SYNTHESIS
  `ifndef YOSYS
    `ifdef VERILATOR
      `define ysyx_25110284_SIMULATION
      `define ysyx_25110284_DPI
    `elsif __ICARUS__
      `define ysyx_25110284_SIMULATION
    `endif
  `endif
`endif

// 裸 RTL 默认作为 SoC 集成文件使用；独立 NPC 仿真必须显式定义 ysyx_25110284_NPC_TARGET。
`ifdef ysyx_25110284_NPC_TARGET
  `ifdef ysyx_25110284_SOC_TARGET
    `error "ysyx_25110284_NPC_TARGET and ysyx_25110284_SOC_TARGET cannot both be defined"
  `endif
`else
  `ifndef ysyx_25110284_SOC_TARGET
    `define ysyx_25110284_SOC_TARGET
  `endif
`endif

//基础参数
`define ysyx_25110284_NPC_MEM_DELAY 3'd0

`ifdef ysyx_25110284_NPC_TARGET
  `define ysyx_25110284_PC_START 32'h80000000
`elsif ysyx_25110284_SOC_TARGET
  `define ysyx_25110284_PC_START 32'h30000000
`endif

// AXI 主机到从机的信号捆。当前 NPC 只发起单拍事务，
// 但这里保留完整 AXI4 顶层接口需要的 ID/LEN/SIZE/BURST/LAST 信号。
typedef struct packed {
    // 写地址通道
    logic        awvalid;
    logic [31:0] awaddr;
    logic  [3:0] awid;
    logic  [7:0] awlen;
    logic  [2:0] awsize;
    logic  [1:0] awburst;

    // 写数据通道
    logic        wvalid;
    logic [31:0] wdata;
    logic  [3:0] wstrb;
    logic        wlast;

    // 写响应通道
    logic        bready;

    // 读地址通道
    logic        arvalid;
    logic [31:0] araddr;
    logic  [3:0] arid;
    logic  [7:0] arlen;
    logic  [2:0] arsize;
    logic  [1:0] arburst;

    // 读数据通道
    logic        rready;
} axi_m2s_bundle_t;

// AXI 从机到主机的信号捆。
typedef struct packed {
    // 写地址、写数据通道
    logic        awready;
    logic        wready;

    // 写响应通道
    logic        bvalid;
    logic  [1:0] bresp;
    logic  [3:0] bid;

    // 读地址通道
    logic        arready;

    // 读数据通道
    logic        rvalid;
    logic  [1:0] rresp;
    logic [31:0] rdata;
    logic        rlast;
    logic  [3:0] rid;
} axi_s2m_bundle_t;

// 指令操作编码。流水线只保存 op，不再保存大量 one-hot is_* 标志。
`define ysyx_25110284_OP_INVALID 6'd0
`define ysyx_25110284_OP_ADD     6'd1
`define ysyx_25110284_OP_SUB     6'd2
`define ysyx_25110284_OP_SLL     6'd3
`define ysyx_25110284_OP_SLT     6'd4
`define ysyx_25110284_OP_SLTU    6'd5
`define ysyx_25110284_OP_XOR     6'd6
`define ysyx_25110284_OP_SRL     6'd7
`define ysyx_25110284_OP_SRA     6'd8
`define ysyx_25110284_OP_OR      6'd9
`define ysyx_25110284_OP_AND     6'd10
`define ysyx_25110284_OP_ADDI    6'd11
`define ysyx_25110284_OP_SLLI    6'd12
`define ysyx_25110284_OP_SLTI    6'd13
`define ysyx_25110284_OP_SLTIU   6'd14
`define ysyx_25110284_OP_XORI    6'd15
`define ysyx_25110284_OP_SRLI    6'd16
`define ysyx_25110284_OP_SRAI    6'd17
`define ysyx_25110284_OP_ORI     6'd18
`define ysyx_25110284_OP_ANDI    6'd19
`define ysyx_25110284_OP_LB      6'd20
`define ysyx_25110284_OP_LH      6'd21
`define ysyx_25110284_OP_LW      6'd22
`define ysyx_25110284_OP_LBU     6'd23
`define ysyx_25110284_OP_LHU     6'd24
`define ysyx_25110284_OP_SB      6'd25
`define ysyx_25110284_OP_SH      6'd26
`define ysyx_25110284_OP_SW      6'd27
`define ysyx_25110284_OP_BEQ     6'd28
`define ysyx_25110284_OP_BNE     6'd29
`define ysyx_25110284_OP_BLT     6'd30
`define ysyx_25110284_OP_BGE     6'd31
`define ysyx_25110284_OP_BLTU    6'd32
`define ysyx_25110284_OP_BGEU    6'd33
`define ysyx_25110284_OP_LUI     6'd34
`define ysyx_25110284_OP_AUIPC   6'd35
`define ysyx_25110284_OP_JAL     6'd36
`define ysyx_25110284_OP_JALR    6'd37
`define ysyx_25110284_OP_CSRRS   6'd38
`define ysyx_25110284_OP_CSRRW   6'd39
`define ysyx_25110284_OP_ECALL   6'd40
`define ysyx_25110284_OP_MRET    6'd41
`define ysyx_25110284_OP_FENCE_I 6'd42
`define ysyx_25110284_OP_EBREAK  6'd43

typedef struct packed {
    logic [31:0] imm;
    logic  [5:0] op;
    logic        illegal_inst;
} inst_decode_bundle_t;

// 随指令向流水线下游传递的异常信息。
typedef struct packed {
    logic       valid;
    logic [3:0] cause;
} exception_bundle_t;

// IF -> ID: 取指级送给译码级的一条指令。
typedef struct packed {
    logic [31:0] pc;
    logic [31:0] inst;
    exception_bundle_t exception;
`ifndef YOSYS
    logic [63:0] fetch_cycle;
`endif
} if_to_id_bundle_t;

// ID -> EX: 译码结果和从寄存器堆读出的操作数。
typedef struct packed {
    logic [31:0] pc;
    logic [31:0] inst;
    logic        pred_taken;
    inst_decode_bundle_t idu_bundle;
    logic  [4:0] rd;
    logic  [4:0] rs1;
    logic  [4:0] rs2;
    logic [31:0] rs1_data;
    logic [31:0] rs2_data;
    exception_bundle_t exception;
`ifndef YOSYS
    logic [63:0] fetch_cycle;
`endif
} id_to_ex_bundle_t;

// EX -> LS: result 是非 load 指令的写回值或访存地址。
typedef struct packed {
    logic [31:0] pc;
    logic [31:0] inst;
    inst_decode_bundle_t idu_bundle;
    logic  [4:0] rd;
    logic [31:0] result;
    logic [31:0] store_or_csr_data;
    logic [31:0] next_pc;
    exception_bundle_t exception;
`ifndef YOSYS
    logic [63:0] fetch_cycle;
`endif
} ex_to_ls_bundle_t;

// LS -> WB: 通用寄存器写回值已选好，CSR 指令还要同时写入新 CSR 值。
typedef struct packed {
    logic [31:0] pc;
    logic [31:0] inst;
    inst_decode_bundle_t idu_bundle;
    logic  [4:0] rd;
    logic [31:0] rd_data;
    logic [31:0] CSR_alu_result;
    logic [31:0] next_pc;
    exception_bundle_t exception;
`ifndef YOSYS
    logic [31:0] alu_result;  // DiffTest 在 load 提交时仍需要原始地址
    logic [63:0] fetch_cycle;
`endif
} ls_to_wb_bundle_t;

// ID 最终操作数来源。
`define ysyx_25110284_OPERAND_FROM_REG  2'd0
`define ysyx_25110284_OPERAND_FROM_EX   2'd1
`define ysyx_25110284_OPERAND_FROM_LS   2'd2
`define ysyx_25110284_OPERAND_FROM_WB   2'd3

// 流水级未向下游发送时的原因编码。
`define ysyx_25110284_STAGE_REASON_NO_INPUT  3'd0
`define ysyx_25110284_STAGE_REASON_REDIRECT  3'd1
`define ysyx_25110284_STAGE_REASON_EXCEPTION 3'd2
`define ysyx_25110284_STAGE_REASON_HAZARD    3'd3
`define ysyx_25110284_STAGE_REASON_DOWNSTREAM 3'd4
`define ysyx_25110284_STAGE_REASON_MEMORY    3'd5
`define ysyx_25110284_STAGE_REASON_OTHER     3'd6

`endif
