include $(AM_HOME)/scripts/isa/riscv.mk
include $(AM_HOME)/scripts/platform/npc.mk
COMMON_CFLAGS += -march=rv32e_zicsr_zifencei -mabi=ilp32e  # overwrite
LDFLAGS       += -melf32lriscv                    # overwrite

# NPC 没有 SoC 的 flash/SDRAM memory regions，RTT 需要专用的 extra linker script。
ifneq ($(filter -T extra.ld,$(LDFLAGS)),)
LDFLAGS := -T $(AM_HOME)/scripts/rtt_extra_npc.ld \
           $(filter-out -T extra.ld,$(LDFLAGS))
endif

AM_SRCS += riscv/npc/libgcc/div.S \
           riscv/npc/libgcc/muldi3.S \
           riscv/npc/libgcc/multi3.c \
           riscv/npc/libgcc/ashldi3.c \
           riscv/npc/libgcc/unused.c
