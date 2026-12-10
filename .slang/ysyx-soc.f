# SoC 顶层由 make -C ysyxSoC verilog 生成。
-f .slang/common/npc-rtl.f
--top ysyxSoCFull
-I ysyxSoC/perip/spi/rtl
-I ysyxSoC/perip/uart16550/rtl

npc/rtl/top/ysyx_25080230.sv
ysyxSoC/build/ysyxSoCFull.v
ysyxSoC/perip/amba/amba_delayer_timebase.v
ysyxSoC/perip/amba/apb_delayer.v
ysyxSoC/perip/amba/axi4_delayer.sv
ysyxSoC/perip/bitrev/bitrev.v
ysyxSoC/perip/flash/flash.v
ysyxSoC/perip/gpio/gpio_top_apb.v
ysyxSoC/perip/ps2/ps2_top_apb.v
ysyxSoC/perip/psram/efabless/EF_PSRAM_CTRL.v
ysyxSoC/perip/psram/efabless/EF_PSRAM_CTRL_wb.v
ysyxSoC/perip/psram/psram.v
ysyxSoC/perip/psram/psram_top_apb.v
ysyxSoC/perip/sdram/core_sdram_axi4/sdram_axi_core.v
ysyxSoC/perip/sdram/core_sdram_axi4/sdram_axi_pmem.v
ysyxSoC/perip/sdram/core_sdram_axi4/sdram_axi.v
ysyxSoC/perip/sdram/sdram.v
ysyxSoC/perip/sdram/sdram_top_apb.v
ysyxSoC/perip/sdram/sdram_top_axi.v
ysyxSoC/perip/spi/rtl/*.v
ysyxSoC/perip/uart16550/rtl/*.v
ysyxSoC/perip/vga/vga_top_apb.v
