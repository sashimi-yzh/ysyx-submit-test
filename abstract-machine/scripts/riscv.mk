# RV32E 和 RV32 共用源码，按 ISA 选择编译器 ABI。
AM_SRCS := $(addprefix runner/, bootloader.c cte.c mpe.c start.S trap.S trm.c vme.c \
           ioe/gpu.c ioe/input.c ioe/ioe.c ioe/timer.c ioe/uart.c \
           libgcc/ashldi3.c libgcc/div.S libgcc/muldi3.S libgcc/multi3.c \
           libgcc/unsupported-fp.c)
ARCH_H := arch/riscv.h
AM_CONFIG_CPPFLAGS := -DISA=AM_ISA_ID_$(ISA) -DPLATFORM=AM_PLATFORM_ID_$(PLATFORM)

CROSS_COMPILE ?= riscv64-linux-gnu-
ifeq ($(ISA),riscv32e)
RISCV_MARCH := rv32e_zicsr_zifencei
RISCV_MABI := ilp32e
else ifeq ($(ISA),riscv32)
RISCV_MARCH := rv32i_zicsr_zifencei
RISCV_MABI := ilp32
else
$(error runner requires ISA=riscv32e or ISA=riscv32)
endif

COMMON_CFLAGS := -fno-pic -march=$(RISCV_MARCH) -mabi=$(RISCV_MABI) -mcmodel=medany -mstrict-align
CFLAGS        += $(COMMON_CFLAGS) -static -ffreestanding -fdata-sections -ffunction-sections
CFLAGS        += -D__ISA__=\"$(ISA)\" -D__ISA_$(call make_identifier,$(ISA))__ \
                 -D__ARCH__=$(BUILD_KEY) -D__ARCH_$(call make_identifier,$(BUILD_KEY))__
ASFLAGS       += $(COMMON_CFLAGS) -O0
LDFLAGS       += -melf32lriscv --gc-sections -e _start

# 扩展脚本在内存定义之后、主链接布局之前解析。
LDSCRIPTS += $(AM_HOME)/scripts/$(PLATFORM)-memory.ld
LDSCRIPTS_AFTER += $(AM_HOME)/scripts/$(PLATFORM).ld

MAINARGS_MAX_LEN = 64
include $(AM_HOME)/scripts/platform/npc.mk
CFLAGS += -DMAINARGS_MAX_LEN=$(MAINARGS_MAX_LEN) -DMAINARGS_PLACEHOLDER=$(MAINARGS_PLACEHOLDER)
RAW_IMAGE := $(IMAGE).raw.bin
RUN_IMAGE := $(IMAGE).bin
MAINARGS_FILE := $(IMAGE).mainargs

image: $(IMAGE).txt $(RUN_IMAGE)

$(IMAGE).txt: $(IMAGE).elf
	@$(OBJDUMP) -d $< > $@

$(RAW_IMAGE): $(IMAGE).elf
	@echo + OBJCOPY "->" $@
	@$(OBJCOPY) -S -O binary $< $@

am_shell_quote = '$(subst ','"'"',$(1))'

$(MAINARGS_FILE): force
	@mkdir -p $(dir $@)
	@printf '%s\n' $(call am_shell_quote,$(mainargs)) > $@.tmp
	@cmp -s $@.tmp $@ || mv $@.tmp $@
	@rm -f $@.tmp

# 每次从原始镜像注入参数，使 mainargs 可以反复修改。
$(RUN_IMAGE): $(RAW_IMAGE) $(MAINARGS_FILE) $(AM_HOME)/tools/insert-arg.py
	@cp $(RAW_IMAGE) $@
	@python3 $(AM_HOME)/tools/insert-arg.py $@ $(MAINARGS_MAX_LEN) \
	  $(MAINARGS_PLACEHOLDER) $(call am_shell_quote,$(mainargs))

insert-arg: $(RUN_IMAGE)
.PHONY: insert-arg
