#!/usr/bin/env python3

import os
import re
import subprocess
import sys
from pathlib import Path


MAINARGS = "test"
STA_FREQ_MHZ = 1000.0
ANSI_RE = re.compile(r"\x1B\[[0-9;]*[mK]")
AREA_RE = re.compile(
    r"Chip area for module '[^']+':\s*([0-9]+(?:\.[0-9]+)?)"
)


class PerfError(RuntimeError):
    pass


def run(command: list[str], cwd: Path | None = None,
        env: dict[str, str] | None = None) -> None:
    try:
        subprocess.run(command, cwd=cwd, env=env, check=True)
    except FileNotFoundError as error:
        raise PerfError(f"command not found: {command[0]}") from error
    except subprocess.CalledProcessError as error:
        raise PerfError(
            f"command failed with exit code {error.returncode}: "
            f"{' '.join(command)}"
        ) from error


def git_value(ysyx_home: Path, args: list[str],
              fallback: str = "unknown") -> str:
    result = subprocess.run(
        ["git", "-C", str(ysyx_home), *args],
        capture_output=True,
        text=True,
        check=False,
    )
    return result.stdout.strip() if result.returncode == 0 else fallback


def apb_delayer_config(ysyx_home: Path) -> str:
    path = ysyx_home / "ysyxSoC/perip/amba/apb_delayer.v"
    try:
        lines = path.read_text(encoding="utf-8").splitlines()[1:4]
    except OSError as error:
        raise PerfError(f"cannot read APB delayer config: {path}") from error
    return " ".join(" ".join(line.split()) for line in lines)


def run_simulation(binary: Path, microbench_dir: Path, am_arch: str,
                   nemu_home: Path, raw_path: Path) -> None:
    command = [
        str(binary),
        str(microbench_dir / "build" / f"microbench-{am_arch}.bin"),
        str(microbench_dir / "build" / f"microbench-{am_arch}.elf"),
        "--diff",
        str(nemu_home / "build/riscv32-nemu-interpreter-so"),
    ]
    with raw_path.open("a", encoding="utf-8") as log:
        try:
            process = subprocess.Popen(
                command,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
                bufsize=1,
            )
        except OSError as error:
            raise PerfError(f"cannot start simulator: {binary}") from error

        assert process.stdout is not None
        for line in process.stdout:
            sys.stdout.write(line)
            sys.stdout.flush()
            log.write(line)
            log.flush()
        process.wait()

    output = raw_path.read_text(encoding="utf-8", errors="replace")
    if "HIT GOOD TRAP" not in output:
        raise PerfError(
            f"simulation did not reach HIT GOOD TRAP; raw log: {raw_path}"
        )


def parse_fmax(report_path: Path) -> float:
    frequencies = []
    for line in report_path.read_text(encoding="utf-8").splitlines():
        if "core_clock" not in line:
            continue
        fields = line.split("|")
        if len(fields) < 9:
            continue
        delay_type = fields[3].strip()
        if delay_type not in ("max", "min"):
            continue
        try:
            frequency = float(fields[8].strip())
        except ValueError:
            continue
        if frequency > 0:
            frequencies.append(frequency)
    if not frequencies:
        raise PerfError(f"no valid frequency in STA report: {report_path}")
    return min(frequencies)


def parse_area(synth_stat_path: Path) -> float:
    matches = AREA_RE.findall(synth_stat_path.read_text(encoding="utf-8"))
    if not matches:
        raise PerfError(f"no chip area in synthesis report: {synth_stat_path}")
    return float(matches[-1])


def write_summary(raw_path: Path, summary_path: Path,
                  sta_report: Path, synth_stat: Path,
                  target_frequency: float) -> None:
    raw_output = raw_path.read_text(encoding="utf-8", errors="replace")
    marker = raw_output.find("总体统计")
    if marker < 0:
        raise PerfError(f"statistics section not found; raw log: {raw_path}")

    cleaned_lines = []
    for line in raw_output[marker:].splitlines():
        line = ANSI_RE.sub("", line)
        cleaned_lines.append(re.sub(r"^\[statistics\]\s*", "", line))

    fmax = parse_fmax(sta_report)
    area = parse_area(synth_stat)
    summary = "\n".join(cleaned_lines).rstrip()
    summary += (
        "\n\n综合与主频统计\n"
        "+--------------+------------+-----------+\n"
        "| 指标         | 数值       | 单位      |\n"
        "+--------------+------------+-----------+\n"
        f"| 综合目标频率 | {target_frequency:<10g} | MHz       |\n"
        f"| 端点频率     | {fmax:<10.3f} | MHz       |\n"
        f"| 综合面积     | {area:<10.3f} | cell area |\n"
        "+--------------+------------+-----------+\n"
    )
    summary_path.write_text(summary, encoding="utf-8")
    sys.stdout.write(summary)


def main() -> int:
    npc_home = Path(__file__).resolve().parents[1]
    ysyx_home = npc_home.parent
    microbench_dir = ysyx_home / "am-kernels/benchmarks/microbench"
    nemu_home = Path(os.environ.get("NEMU_HOME") or ysyx_home / "nemu")
    yosys_sta = ysyx_home / "yosys-sta"
    yosys_sta_compat = npc_home / "scripts/yosys-sta"
    perf_dir = npc_home / "build/perf"
    raw_path = perf_dir / f".microbench-{MAINARGS}.tmp"
    summary_path = perf_dir / f"microbench-{MAINARGS}-summary.txt"
    frequency_tag = f"{STA_FREQ_MHZ:g}"
    sta_dir = perf_dir / "sta" / f"ysyx_25110284-{frequency_tag}MHz"
    sta_report = sta_dir / "ysyx_25110284.rpt"
    synth_stat = sta_dir / "synth_stat.txt"
    top_name = "ysyxSoCFull"
    am_arch = "riscv32e-ysyxsoc"
    make = os.environ.get("MAKE", "make")

    perf_dir.mkdir(parents=True, exist_ok=True)
    make_env = os.environ.copy()
    make_env["AM_HOME"] = str(ysyx_home / "abstract-machine")
    make_env["NEMU_HOME"] = str(nemu_home)
    run(
        [
            make,
            "-C", str(microbench_dir),
            f"ARCH={am_arch}",
            f"mainargs={MAINARGS}",
            "insert-arg",
        ],
        env=make_env,
    )

    metadata = (
        f"commit  = {git_value(ysyx_home, ['rev-parse', '--short=12', 'HEAD'])}\n"
        f"tree    = {'dirty' if git_value(ysyx_home, ['status', '--porcelain', '--untracked-files=normal', '--', 'npc', 'ysyxSoC', 'abstract-machine', 'am-kernels'], '') else 'clean'}\n"
        f"target  = {top_name}\n"
        "config  = SOC_BATCH=y SOC_STATISTICS=y\n"
        f"apb     = {apb_delayer_config(ysyx_home)}\n"
        "bench   = microbench\n"
        f"mainargs= {MAINARGS}\n\n"
    )
    raw_path.write_text(metadata, encoding="utf-8")

    print(f"running microbench {MAINARGS}...")
    run_simulation(
        npc_home / "build" / top_name,
        microbench_dir,
        am_arch,
        nemu_home,
        raw_path,
    )
    print("simulation finished")

    sta_dir.parent.mkdir(parents=True, exist_ok=True)
    rtl_files = " ".join(
        str(path) for path in sorted((npc_home / "vsrc").rglob("*.v"))
    )
    sta_env = os.environ.copy()
    sta_env["YSYX_YOSYS_SCRIPT_DIR"] = str(yosys_sta / "scripts")
    sta_env["VERILOG_INCLUDE_DIRS"] = os.environ.get(
        "YOSYS_INCLUDE_DIRS", str(npc_home / "vsrc")
    )
    sta_env["VERILOG_DEFINES"] = os.environ.get(
        "SYNTH_DEFINES", "ysyx_25110284_NPC_TARGET YOSYS"
    )
    run(
        [
            make,
            "-C", str(yosys_sta),
            "sta",
            "DESIGN=ysyx_25110284",
            f"RTL_FILES={rtl_files}",
            f"SCRIPT_DIR={yosys_sta_compat}",
            f"SDC_FILE={yosys_sta / 'scripts/default.sdc'}",
            f"CLK_FREQ_MHZ={STA_FREQ_MHZ:g}",
            "CLK_PORT_NAME=clock",
            f"O={perf_dir / 'sta'}",
        ],
        env=sta_env,
    )
    print(f"STA reports: {sta_dir}")

    if not raw_path.is_file() or raw_path.stat().st_size == 0:
        raise PerfError(f"missing simulation output: {raw_path}")
    if not sta_report.is_file() or sta_report.stat().st_size == 0:
        raise PerfError(f"missing STA report: {sta_report}")

    write_summary(
        raw_path,
        summary_path,
        sta_report,
        synth_stat,
        STA_FREQ_MHZ,
    )
    print(f"performance summary: {summary_path}")
    raw_path.unlink()
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except PerfError as error:
        print(f"perf: {error}", file=sys.stderr)
        raise SystemExit(1)
