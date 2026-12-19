`include "NPC_defines.v"

`ifdef ysyx_25110284_RTL_STATISTICS
`ifndef YOSYS
module ysyx_25110284_StageStats (
  input clk,
  input rst,
  input STA_stage_fire,
  input [2:0] STA_no_send_reason,

  output reg [63:0] STA_no_input_cycles,
  output reg [63:0] STA_redirect_cycles,
  output reg [63:0] STA_exception_cycles,
  output reg [63:0] STA_hazard_cycles,
  output reg [63:0] STA_downstream_stall_cycles,
  output reg [63:0] STA_memory_wait_cycles,
  output reg [63:0] STA_other_cycles
);

  always @(posedge clk or posedge rst) begin
    if (rst) begin
      STA_no_input_cycles         <= 64'b0;
      STA_redirect_cycles         <= 64'b0;
      STA_exception_cycles        <= 64'b0;
      STA_hazard_cycles           <= 64'b0;
      STA_downstream_stall_cycles <= 64'b0;
      STA_memory_wait_cycles      <= 64'b0;
      STA_other_cycles            <= 64'b0;
    end else begin
      if (!STA_stage_fire) begin
        case (STA_no_send_reason)
          `ysyx_25110284_STAGE_REASON_NO_INPUT:
            STA_no_input_cycles <= STA_no_input_cycles + 1'b1;
          `ysyx_25110284_STAGE_REASON_REDIRECT:
            STA_redirect_cycles <= STA_redirect_cycles + 1'b1;
          `ysyx_25110284_STAGE_REASON_EXCEPTION:
            STA_exception_cycles <= STA_exception_cycles + 1'b1;
          `ysyx_25110284_STAGE_REASON_HAZARD:
            STA_hazard_cycles <= STA_hazard_cycles + 1'b1;
          `ysyx_25110284_STAGE_REASON_DOWNSTREAM:
            STA_downstream_stall_cycles <=
                STA_downstream_stall_cycles + 1'b1;
          `ysyx_25110284_STAGE_REASON_MEMORY:
            STA_memory_wait_cycles <= STA_memory_wait_cycles + 1'b1;
          default:
            STA_other_cycles <= STA_other_cycles + 1'b1;
        endcase
      end
    end
  end

endmodule
`endif
`endif
