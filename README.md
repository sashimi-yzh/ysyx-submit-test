# "一生一芯"工程项目

本仓库是你的"一生一芯" (ysyx) 工作区，核心作业与设计源码已提交：

- `abstract-machine` / `nemu` / `npc` — 直接跟踪的阶段作业和 CPU/RTL 源码
- `am-kernels` / `nvboard` / `yosys-sta` — 外部依赖，由初始化脚本自动补齐
- `patch/rt-thread-am` / `patch/ysyxSoC` — 相对上游仓库的补丁；`setup.sh` 会拉取源码后应用
- `E` — 自定义实验，含 `E4`(EMU 实验) 与 `E5`(nvboard 自定义板卡 nv1~nv8)

## 在新电脑上开始工作

```bash
git clone -b B_stage git@github.com:Pijitailai-lz/ysyx_25110284.git ysyx-workbench
cd ysyx-workbench
source ./setup.sh            # 设环境变量 + 装依赖 + 下工具链 + 补齐 external 仓库 + 自动 make dev-init
make -C nemu menuconfig      # 首次：选择 NEMU 目标架构
make -C npc menuconfig       # 首次：选择 NPC/SoC 仿真目标
```

之后即可在 `nemu`/`npc` 下 `make` 编译、在 `nvboard` 下编译板卡，或在 `ysyxSoC` 下 `make verilog` 生成 SoC。

## 环境

`source ./setup.sh` 会：

- 设置 `YSYX_HOME`、`NEMU_HOME`、`AM_HOME`、`NPC_HOME`、`NVBOARD_HOME`
- 在 Ubuntu/Debian 上安装缺失依赖（build-essential、riscv64 工具链、SDL2、readline 等）
- 下载 OSS CAD Suite（Verilator / Yosys）到 `.tools/`
- 下载并编译 Capstone（NEMU 用）
- 自动补齐 `am-kernels`、`nvboard`、`yosys-sta` 和 `ysyxSoC`
- 补齐 `rt-thread-am`（NPC RTT 目标）并应用 `patch/` 中的补丁
- 当 `ysyxSoC` 缺 `rocket-chip`/`firtool`（被 gitignore）时，自动执行 `cd ysyxSoC && make dev-init` 补齐

仅检查环境而不安装依赖：

```bash
source ./setup.sh --check
```

## 说明

`init.sh` 保持上游原始版本。换电脑或补齐依赖时请使用 `source ./setup.sh`，不要运行 `init.sh`，避免重复克隆子项目和创建额外提交。

[lecture note]: https://ysyx.oscc.cc/docs/

STUID - ysyx_25110284

Original repo - https://github.com/Pijitailai-lz/ysyx-Bstage-CI

Original branch - B_stage
