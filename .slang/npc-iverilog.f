# 使用导出 Verilog 前的 RTL，便于在测试台与 CPU 源码之间跳转。
-f .slang/common/npc-rtl.f
-DSYNTHESIS
--top tb
npc/rtl/top/ysyx_25080230.sv
npc/iverilog/axi_memory.sv
npc/iverilog/tb.sv
