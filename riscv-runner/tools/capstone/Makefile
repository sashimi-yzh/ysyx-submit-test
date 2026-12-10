# Adapted from NJU-ProjectN/nemu tools/capstone/Makefile (e69f07f).
# Copyright (c) 2014-2024 Zihao Yu, Nanjing University
# SPDX-License-Identifier: MulanPSL-2.0

.DEFAULT_GOAL := all
REPO_PATH := repo
CAPSTONE := $(REPO_PATH)/libcapstone.a

all: $(CAPSTONE)

# Capstone 使用自己的编译选项，AM 传入的调试选项只用于 runner。
# make -n 也会执行递归规则，repo 尚未下载时跳过子 make。
$(CAPSTONE): private MAKEOVERRIDES =
$(CAPSTONE):
	@test -f "$(REPO_PATH)/Makefile" || \
	  git -c advice.detachedHead=false clone --depth=1 --branch 5.0.3 \
	  https://github.com/capstone-engine/capstone.git "$(REPO_PATH)"
	+@test ! -f "$(REPO_PATH)/Makefile" || \
	  env -u CFLAGS -u CPPFLAGS -u LDFLAGS $(MAKE) -C "$(REPO_PATH)" CC="$(CC)" \
	  CAPSTONE_ARCHS=riscv CAPSTONE_SHARED=no libcapstone.a

# 清理库和目标文件，保留源码供下一次构建复用。
clean:
	+@test ! -f "$(REPO_PATH)/Makefile" || $(MAKE) -C "$(REPO_PATH)" clean

.PHONY: all clean
