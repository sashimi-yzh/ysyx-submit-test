# 将 ARCH 参数转换为 AM 的默认配置。
ifeq ($(strip $(ARCH)),native)
override ISA := x86
override PLATFORM := native
else ifneq ($(strip $(ARCH)),)
CI_ARCHES := riscv32-npc riscv32e-npc \
             riscv32-ysyxsoc riscv32e-ysyxsoc \
             riscv32-nemu riscv32e-nemu
ifneq ($(strip $(ARCH)),$(firstword $(filter $(CI_ARCHES),$(ARCH))))
$(error Unsupported ARCH=$(ARCH))
endif

CI_ARCH_PARTS := $(subst -, ,$(ARCH))
CI_ARCH_TARGET := $(word 2,$(CI_ARCH_PARTS))
ISA ?= $(firstword $(CI_ARCH_PARTS))
PLATFORM ?= $(if $(filter npc,$(CI_ARCH_TARGET)),core,soc)
DUT ?= $(if $(filter nemu,$(CI_ARCH_TARGET)),nemu,npc)
endif
