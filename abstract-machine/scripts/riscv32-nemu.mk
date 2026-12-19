include $(AM_HOME)/scripts/isa/riscv.mk
include $(AM_HOME)/scripts/platform/nemu.mk
CFLAGS  += -DISA_H=\"riscv/riscv.h\"               # -D dedine
COMMON_CFLAGS += -march=rv32im_zicsr -mabi=ilp32   # overwrite
LDFLAGS       += -melf32lriscv                     # overwrite

ifneq ($(filter -T extra.ld,$(LDFLAGS)),)
LDFLAGS := -T $(AM_HOME)/scripts/rtt_extra_nemu.ld \
           $(filter-out -T extra.ld,$(LDFLAGS))
endif

AM_SRCS += riscv/nemu/start.S \
           riscv/nemu/cte.c \
           riscv/nemu/trap.S \
           riscv/nemu/vme.c
