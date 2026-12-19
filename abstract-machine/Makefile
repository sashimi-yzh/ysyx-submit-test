# Abstract Machine 内核与库的通用构建规则。

# 执行 `make html` 时，将 Makefile 中的非注释行缩进为 Markdown 代码块，
# 再通过 markdown_py 生成便于阅读的 Makefile.html；使用前需要安装 python-markdown。
html:
	cat Makefile | sed 's/^\([^#]\)/    \1/g' | markdown_py > Makefile.html
# 声明 html 为伪目标，避免同名文件导致该命令被跳过。
.PHONY: html

## 1. 设置默认目标并检查构建环境

# MAKECMDGOALS 保存命令行指定的目标；直接执行 make 时该变量为空。
# 此时把 image 设为当前目标和默认目标，用于生成裸机程序镜像。
ifeq ($(MAKECMDGOALS),)
  MAKECMDGOALS  = image
  .DEFAULT_GOAL = image
endif

# clean、clean-all 和 html 不需要完整的编译环境。
# 当当前目标不是这三者时，才执行下面的环境和输入检查。
ifeq ($(findstring $(MAKECMDGOALS),clean|clean-all|html),)

# 在 Makefile 解析阶段打印模块名、构建目标和目标架构，便于确认本次构建配置。
$(info # Building $(NAME)-$(MAKECMDGOALS) [$(ARCH)])

# 通过 AM 的公共头文件检查 AM_HOME 是否指向有效的 Abstract Machine 仓库。
# 如果文件不存在，则立即终止构建并报告环境变量配置错误。
ifeq ($(wildcard $(AM_HOME)/am/include/am.h),)
  $(error $$AM_HOME must be an AbstractMachine repo)
endif

# 扫描 scripts 目录下的架构配置文件，并依次去除目录名和 .mk 后缀，
# 得到当前仓库支持的 ARCH 列表。
ARCHS = $(basename $(notdir $(shell ls $(AM_HOME)/scripts/*.mk)))
# 检查用户指定的 ARCH 是否位于支持列表中；不支持时打印合法取值并终止构建。
ifeq ($(filter $(ARCHS), $(ARCH)), )
  $(error Expected $$ARCH in {$(ARCHS)}, Got "$(ARCH)")
endif

# ARCH 使用“指令集-运行平台”的命名方式，例如 x86_64-qemu。
# 先把连字符替换为空格，再分别取出第一段 ISA 和第二段 PLATFORM。
ARCH_SPLIT = $(subst -, ,$(ARCH))
ISA        = $(word 1,$(ARCH_SPLIT))
PLATFORM   = $(word 2,$(ARCH_SPLIT))

# 每个引用本文件的子项目都必须先定义 SRCS；未定义表示没有可编译的输入。
ifeq ($(flavor SRCS), undefined)
  $(error Nothing to build)
endif

# 结束仅对编译类目标生效的环境检查。
endif

## 2. 计算构建目录和输出文件

# 记录发起构建的子项目目录，并为不同 ARCH 使用独立的目标文件目录。
WORK_DIR  = $(shell pwd)
DST_DIR   = $(WORK_DIR)/build/$(ARCH)
# Makefile 解析时提前创建目标目录，保证后续规则有位置存放生成文件。
$(shell mkdir -p $(DST_DIR))

# IMAGE_REL 用于显示相对路径，IMAGE 是最终程序镜像的绝对路径前缀，
# ARCHIVE 是当前模块生成的静态库路径。
IMAGE_REL = build/$(NAME)-$(ARCH)
IMAGE     = $(abspath $(IMAGE_REL))
ARCHIVE   = $(WORK_DIR)/build/$(NAME)-$(ARCH).a

# 将 SRCS 中每个源文件去除扩展名、补上 .o，并放到对应架构的目标目录中。
OBJS      = $(addprefix $(DST_DIR)/, $(addsuffix .o, $(basename $(SRCS))))
# 所有程序默认依赖 am 和 klib；sort 同时完成排序和去重。
LIBS     := $(sort $(LIBS) am klib)
# 链接输入最初包含当前项目的目标文件，后面还会追加各依赖库的静态库。
LINKAGE   = $(OBJS)

## 3. 配置工具链和通用参数

# CROSS_COMPILE 是交叉工具链的命令前缀，例如 riscv64-linux-gnu-。
# gcc 同时用于编译 C 文件和处理需要预处理的 .S 汇编文件。
AS        = $(CROSS_COMPILE)gcc
CC        = $(CROSS_COMPILE)gcc
CXX       = $(CROSS_COMPILE)g++
# ld 负责链接 ELF，ar 负责生成静态库。
LD        = $(CROSS_COMPILE)ld
AR        = $(CROSS_COMPILE)ar
# objdump 用于反汇编，objcopy 用于转换 ELF 等文件格式，readelf 用于查看 ELF 信息。
OBJDUMP   = $(CROSS_COMPILE)objdump
OBJCOPY   = $(CROSS_COMPILE)objcopy
READELF   = $(CROSS_COMPILE)readelf

# 加入当前项目以及每个依赖库的 include 目录，再为每个目录补上编译器的 -I 参数。
INC_PATH += $(WORK_DIR)/include $(addsuffix /include/, $(addprefix $(AM_HOME)/, $(LIBS)))
INCFLAGS += $(addprefix -I, $(INC_PATH))

# ARCH_H 指向当前架构对外提供的架构相关头文件。
ARCH_H := arch/$(ARCH).h
# CFLAGS 的主要作用如下：
# -O2 启用二级优化；-MMD 自动生成用户头文件依赖；-Wall -Werror 严格检查警告；
# -D 参数把 ISA、ARCH、PLATFORM 及其大写标识传给源码，并指定 ARCH_H；
# 其余参数关闭裸机环境不需要或不支持的宿主机运行时特性和编译器内建行为。
CFLAGS   += -O2 -MMD -Wall -Werror $(INCFLAGS) \
            -D__ISA__=\"$(ISA)\" -D__ISA_$(shell echo $(ISA) | tr a-z A-Z)__ \
            -D__ARCH__=$(ARCH) -D__ARCH_$(shell echo $(ARCH) | tr a-z A-Z | tr - _) \
            -D__PLATFORM__=$(PLATFORM) -D__PLATFORM_$(shell echo $(PLATFORM) | tr a-z A-Z | tr - _) \
            -DARCH_H=\"$(ARCH_H)\" \
            -fno-asynchronous-unwind-tables -fno-builtin -fno-stack-protector \
            -Wno-main -U_FORTIFY_SOURCE -fvisibility=hidden
# C++ 沿用 C 的通用参数，并关闭标准宿主环境、RTTI 和异常机制。
CXXFLAGS +=  $(CFLAGS) -ffreestanding -fno-rtti -fno-exceptions
# 汇编文件同样生成依赖文件，并使用统一的头文件搜索路径。
ASFLAGS  += -MMD $(INCFLAGS)
# 将栈标记为不可执行，并把每个链接脚本转换成 ld 的 -T 参数。
LDFLAGS  += -z noexecstack $(addprefix -T, $(LDSCRIPTS))

## 4. 加载架构相关配置

# 引入与 ARCH 同名的配置文件，例如 scripts/x86_64-qemu.mk。
# 该文件负责补充架构源文件、编译参数、链接脚本以及镜像生成或运行规则。
# 前缀“-”表示文件缺失时由前面的 ARCH 检查负责报错，此处不重复中断解析。
-include $(AM_HOME)/scripts/$(ARCH).mk

## 5. 编译、归档和链接规则

# 把一个 .c 文件编译成对应的 .o 文件。
# 先创建输出目录并显示正在处理的文件，再用 GNU C11 模式执行编译；-c 表示只生成目标文件、不链接。
$(DST_DIR)/%.o: %.c
	@mkdir -p $(dir $@) && echo + CC $<
	@$(CC) -std=gnu11 $(CFLAGS) -c -o $@ $(realpath $<)

# 把一个 .cc 文件以 C++17 标准编译成对应的 .o 文件。
$(DST_DIR)/%.o: %.cc
	@mkdir -p $(dir $@) && echo + CXX $<
	@$(CXX) -std=c++17 $(CXXFLAGS) -c -o $@ $(realpath $<)

# .cpp 文件与 .cc 文件使用相同的 C++17 编译流程。
$(DST_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@) && echo + CXX $<
	@$(CXX) -std=c++17 $(CXXFLAGS) -c -o $@ $(realpath $<)

# 把一个大写扩展名的 .S 文件编译成 .o；gcc 会先展开其中的预处理指令，再调用汇编器。
$(DST_DIR)/%.o: %.S
	@mkdir -p $(dir $@) && echo + AS $<
	@$(AS) $(ASFLAGS) -c -o $@ $(realpath $<)

# archive 模式只构建当前模块的静态库，不继续链接最终程序镜像。
ifeq ($(MAKECMDGOALS),archive)
# 当前模块的所有 .o 都准备好后，用 ar 将它们打包成 ARCHIVE 指定的 .a 静态库。
$(ARCHIVE): $(OBJS)
	@echo + AR "->" $(shell realpath $@ --relative-to .)
	@$(AR) rcs $@ $^
else
# 非 archive 模式需要构建最终程序。此模板为每个依赖库生成一条递归构建规则：
# 进入对应库目录执行 archive，并把生成的 .a 文件追加到最终链接输入 LINKAGE。
define LIB_TEMPLATE =
$$(AM_HOME)/$(1)/build/$(1)-$$(ARCH).a: force
	@$$(MAKE) -s -C $$(AM_HOME)/$(1) archive
LINKAGE += $$(AM_HOME)/$(1)/build/$(1)-$$(ARCH).a
endef

# 遍历 LIBS，将上面的模板实例化为 am、klib 等依赖库的实际规则。
$(foreach lib, $(LIBS), $(eval $(call LIB_TEMPLATE,$(lib))))
endif

# 当前项目的 .o、依赖库 .a 和链接脚本就绪后，生成最终 ELF 文件。
$(IMAGE).elf: $(LINKAGE) $(LDSCRIPTS)
	@echo \# Creating image [$(ARCH)]
	@echo + LD "->" $(IMAGE_REL).elf
# native 架构使用 C++ 编译器驱动链接，并强制装入静态库中的全部目标文件。
ifneq ($(filter $(ARCH),native),)
	@$(CXX) -o $@ -Wl,--whole-archive $(LINKAGE) -Wl,-no-whole-archive $(LDFLAGS_CXX)
else
# 其他裸机架构直接使用 ld；start-group/end-group 允许解析静态库之间的循环符号依赖。
	@$(LD) $(LDFLAGS) -o $@ --start-group $(LINKAGE) --end-group
endif

# 引入 -MMD 生成的 .d 依赖文件，使头文件变化后相关源文件能够自动重新编译。
# 使用“-include”可在第一次构建、.d 尚不存在时继续执行。
-include $(addprefix $(DST_DIR)/, $(addsuffix .d, $(basename $(SRCS))))

## 6. 顶层目标与清理规则

# image 先依赖 image-dep，image-dep 再依赖最终 ELF，从而建立完整的构建顺序。
# archive 只要求生成当前模块的静态库。
image: image-dep
archive: $(ARCHIVE)
image-dep: $(IMAGE).elf
# 声明这些名称为伪目标，使 make 不会把同名普通文件当成已经完成的目标。
.PHONY: image image-dep archive run

# force 没有实际命令且属于伪目标，因此每次都会被视为需要更新；
# 依赖库规则依赖它，从而保证递归 make 每次都能检查库是否需要重新构建。
force:
.PHONY: force

# 删除当前子项目生成的 HTML 文档和整个 build 目录。
clean:
	rm -rf Makefile.html $(WORK_DIR)/build/
.PHONY: clean

# 查找当前目录第二层及更深位置的 Makefile，并收集它们所在的子项目目录。
CLEAN_ALL = $(dir $(shell find . -mindepth 2 -name Makefile))
# clean-all 先递归清理所有子项目，再执行当前目录的 clean。
clean-all: $(CLEAN_ALL) clean
# 对每个子项目目录静默执行 make clean；命令前的“-”表示某个子项目清理失败时继续处理其余目录。
$(CLEAN_ALL):
	-@$(MAKE) -s -C $@ clean
# 清理目标和动态得到的子项目目录全部按伪目标处理。
.PHONY: clean-all $(CLEAN_ALL)
