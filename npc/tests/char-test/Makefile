# char-test: SoC 里最简单的输出程序
#
#   make        -> 生成 char-test.bin (顺便反汇编到 char-test.txt)
#   make run    -> 编译后用 SoC 仿真跑一遍 (需要先在 npc/ 里 make 出 build/ysyxSoCFull)
#   make clean
#
# 交叉工具链前缀可用 CROSS=... 覆盖, 默认用你 PATH 里的
CROSS   ?= riscv64-unknown-elf-
CC      := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy
OBJDUMP := $(CROSS)objdump

NPC_DIR := $(abspath ../..)

# 和 AM 平台 riscv32e-npc.mk 保持一致
CFLAGS  := -march=rv32e_zicsr -mabi=ilp32e \
           -nostdlib -nostartfiles -ffreestanding -fno-builtin -O2
# 代码节链接到地址 0, 入口 _start; build-id 关掉让 ELF 干净些
LDFLAGS := -Wl,-Ttext=0x0 -Wl,--build-id=none -Wl,-e,_start

all: char-test.bin

char-test.elf: char-test.c
	$(CC) $(CFLAGS) $(LDFLAGS) $< -o $@
	$(OBJDUMP) -d $@ > char-test.txt

char-test.bin: char-test.elf
	$(OBJCOPY) -O binary --only-section=.text $< $@
	@echo "char-test.bin: $$(wc -c < $@) 字节"

# 走 200 拍就够看到字符 A 了 (程序末尾是 while(1), 别用 c)
run: char-test.bin
	@printf 'si 200\nq\n' | $(NPC_DIR)/build/ysyxSoCFull char-test.bin \
	  || echo "(程序末尾是 while(1), 没撞到 trap 是正常的)"

clean:
	rm -f char-test.elf char-test.bin char-test.txt

.PHONY: all run clean
