#!/usr/bin/env bash

# This file must be sourced so the exported variables remain in the current shell.
if [[ "${BASH_SOURCE[0]}" == "$0" ]]; then
  echo "Usage: source ./setup.sh [--check]" >&2
  exit 1
fi

_ysyx_setup_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
export YSYX_HOME="${_ysyx_setup_dir}"
export NEMU_HOME="${YSYX_HOME}/nemu"
export AM_HOME="${YSYX_HOME}/abstract-machine"
export NPC_HOME="${YSYX_HOME}/npc"
export NVBOARD_HOME="${YSYX_HOME}/nvboard"

_ysyx_check_only=false
case "${1:-}" in
  "") ;;
  --check) _ysyx_check_only=true ;;
  -h|--help)
    echo "Usage: source ./setup.sh [--check]"
    echo "  --check  Set environment variables and report missing tools without installing."
    unset _ysyx_setup_dir _ysyx_check_only
    return 0
    ;;
  *)
    echo "Unknown option: $1" >&2
    unset _ysyx_setup_dir _ysyx_check_only
    return 1
    ;;
esac

_ysyx_missing_dirs=()
for _ysyx_dir in "$NEMU_HOME" "$AM_HOME" "$NPC_HOME"; do
  [[ -d "${_ysyx_dir}" ]] || _ysyx_missing_dirs+=("${_ysyx_dir}")
done
if (( ${#_ysyx_missing_dirs[@]} > 0 )); then
  echo "Missing project directories:" >&2
  printf '  %s\n' "${_ysyx_missing_dirs[@]}" >&2
  unset _ysyx_setup_dir _ysyx_check_only _ysyx_dir _ysyx_missing_dirs
  return 1
fi

_ysyx_base_packages=(
  build-essential git make python3 pkg-config curl wget ca-certificates tar gzip
  flex bison libfl-dev
  libsdl2-dev libreadline-dev libncurses-dev liblz4-dev libunwind-dev liblzma-dev
  gcc-riscv64-linux-gnu
)
_ysyx_missing_packages=()
_ysyx_apt=()
if command -v dpkg-query >/dev/null 2>&1; then
  for _ysyx_pkg in "${_ysyx_base_packages[@]}"; do
    dpkg-query -W -f='${Status}' "${_ysyx_pkg}" 2>/dev/null | grep -q 'ok installed' ||
      _ysyx_missing_packages+=("${_ysyx_pkg}")
  done
else
  echo "Automatic dependency installation currently supports Debian/Ubuntu only." >&2
fi
if command -v apt-get >/dev/null 2>&1; then
  _ysyx_apt=(apt-get)
  if (( EUID != 0 )); then
    command -v sudo >/dev/null 2>&1 && _ysyx_apt=(sudo apt-get)
  fi
fi

_ysyx_oss_current="${YSYX_HOME}/.tools/oss-cad-suite-current"
if [[ -x "${_ysyx_oss_current}/bin/verilator" ]]; then
  export PATH="${_ysyx_oss_current}/bin:${PATH}"
fi

_ysyx_toolchain_ok=false
if command -v verilator >/dev/null 2>&1; then
  _ysyx_verilator_version="$(verilator --version 2>/dev/null | awk 'NR == 1 { print $2 }')"
fi
if command -v yosys >/dev/null 2>&1; then
  _ysyx_yosys_version="$(yosys -V 2>/dev/null | awk 'NR == 1 { print $2 }')"
fi
if [[ "${_ysyx_verilator_version:-}" == 5.* ]] && [[ -n "${_ysyx_yosys_version:-}" ]]; then
  _ysyx_yosys_numeric="${_ysyx_yosys_version%%+*}"
  if [[ "$(printf '%s\n' 0.48 "${_ysyx_yosys_numeric}" | sort -V | head -n 1)" == 0.48 ]]; then
    _ysyx_toolchain_ok=true
  fi
fi

_ysyx_missing_repos=()
if [[ "${_ysyx_toolchain_ok}" != true ]]; then
  _ysyx_missing_repos+=(oss-cad-suite)
fi
# am-kernels / nvboard 由初始化脚本从上游补齐，本地目录不进入主仓库。
[[ -d "${YSYX_HOME}/am-kernels/benchmarks" ]] || _ysyx_missing_repos+=(am-kernels)
[[ -d "${NVBOARD_HOME}/src" ]] || _ysyx_missing_repos+=(nvboard)
# ysyxSoC 使用上游源码加 patch/ysyxSoC 中的补丁
[[ -d "${YSYX_HOME}/ysyxSoC/src" ]] || _ysyx_missing_repos+=(ysyxSoC)
[[ -d "${YSYX_HOME}/yosys-sta/.git" ]] || _ysyx_missing_repos+=(yosys-sta)
[[ -f "${NEMU_HOME}/tools/capstone/repo/libcapstone.so.5" ]] || _ysyx_missing_repos+=(capstone)
if [[ ! -x "${YSYX_HOME}/yosys-sta/bin/iEDA" ]] ||
    [[ ! -d "${YSYX_HOME}/yosys-sta/pdk/icsprout55/.git" ]]; then
  _ysyx_missing_repos+=(yosys-sta-components)
fi

if [[ "${_ysyx_check_only}" == true ]]; then
  _ysyx_check_status=0
  if (( ${#_ysyx_missing_packages[@]} > 0 )); then
    echo "Missing packages: ${_ysyx_missing_packages[*]}"
    _ysyx_check_status=1
  fi
  if [[ "${_ysyx_toolchain_ok}" != true ]]; then
    echo "OSS CAD Suite is required (Verilator 5.x and Yosys >= 0.48)."
    _ysyx_check_status=1
  fi
  if (( ${#_ysyx_missing_repos[@]} > 0 )); then
    echo "Missing external repositories: ${_ysyx_missing_repos[*]}"
    _ysyx_check_status=1
  fi
  if (( ${#_ysyx_missing_packages[@]} == 0 )) &&
      (( ${#_ysyx_missing_repos[@]} == 0 )) &&
      [[ "${_ysyx_toolchain_ok}" == true ]]; then
    echo "Environment ready: Verilator ${_ysyx_verilator_version}, Yosys ${_ysyx_yosys_version}."
  fi
  unset _ysyx_setup_dir _ysyx_check_only _ysyx_dir _ysyx_missing_dirs
  unset _ysyx_base_packages _ysyx_missing_packages _ysyx_pkg _ysyx_apt
  unset _ysyx_toolchain_ok _ysyx_verilator_version _ysyx_yosys_version _ysyx_yosys_numeric
  unset _ysyx_missing_repos _ysyx_oss_current
  if (( _ysyx_check_status == 0 )); then
    unset _ysyx_check_status
    return 0
  fi
  unset _ysyx_check_status
  return 1
fi

if (( ${#_ysyx_missing_packages[@]} > 0 )); then
  if (( ${#_ysyx_apt[@]} == 0 )); then
    echo "Install these packages manually: ${_ysyx_missing_packages[*]}" >&2
    return 1
  fi
  "${_ysyx_apt[@]}" update || return 1
  "${_ysyx_apt[@]}" install -y "${_ysyx_missing_packages[@]}" || return 1
fi

if [[ "${_ysyx_toolchain_ok}" != true ]]; then
  if [[ "$(uname -m)" != x86_64 ]]; then
    echo "Automatic OSS CAD Suite installation currently supports x86_64 Linux only." >&2
    return 1
  fi
  _ysyx_oss_api="https://api.github.com/repos/YosysHQ/oss-cad-suite-build/releases/latest"
  _ysyx_oss_info="$(curl -fsSL --retry 3 "${_ysyx_oss_api}" | python3 -c '
import json
import sys

release = json.load(sys.stdin)
assets = [
    asset for asset in release.get("assets", [])
    if asset.get("name", "").startswith("oss-cad-suite-linux-x64-")
    and asset.get("name", "").endswith(".tgz")
]
if not assets:
    raise SystemExit("No linux-x64 OSS CAD Suite asset found in latest release")
print(release["tag_name"] + "\t" + assets[0]["browser_download_url"])
')" || return 1
  IFS=$'\t' read -r _ysyx_oss_tag _ysyx_oss_url <<< "${_ysyx_oss_info}"
  _ysyx_oss_prefix="${YSYX_HOME}/.tools/oss-cad-suite-${_ysyx_oss_tag}"
  _ysyx_oss_archive="${YSYX_HOME}/.tools/downloads/${_ysyx_oss_url##*/}"
  if [[ ! -x "${_ysyx_oss_prefix}/bin/verilator" ]]; then
    mkdir -p "$(dirname "${_ysyx_oss_archive}")" "${_ysyx_oss_prefix}" || return 1
    curl -fL --retry 3 -o "${_ysyx_oss_archive}" "${_ysyx_oss_url}" || return 1
    tar -xzf "${_ysyx_oss_archive}" -C "${_ysyx_oss_prefix}" --strip-components=1 || return 1
  fi
  ln -sfn "${_ysyx_oss_prefix}" "${_ysyx_oss_current}" || return 1
fi
if [[ -x "${_ysyx_oss_current}/bin/verilator" ]]; then
  export PATH="${_ysyx_oss_current}/bin:${PATH}"
fi
_ysyx_verilator_version="$(verilator --version | awk 'NR == 1 { print $2 }')"
_ysyx_yosys_version="$(yosys -V | awk 'NR == 1 { print $2 }')"

_ysyx_clone_latest_branch() {
  local repo_url="$1" branch="$2" destination="$3"
  # 外部测试和工具仓库不进入主仓库；缺失时从上游仓库补齐。
  [[ -e "${destination}" ]] && return 0
  git clone --depth 1 --single-branch --branch "${branch}" \
    "${repo_url}" "${destination}" || return 1
}

_ysyx_clone_patch_repo() {
  local repo_url="$1" branch="$2" destination="$3" backup
  if [[ -e "${destination}" ]] && [[ ! -d "${destination}/.git" ]]; then
    backup="${YSYX_HOME}/.tools/backups/$(basename "${destination}").pre-patch-$(date +%Y%m%d-%H%M%S)"
    mkdir -p "$(dirname "${backup}")" || return 1
    echo "Moving non-git ${destination} to ${backup}" >&2
    mv "${destination}" "${backup}" || return 1
  fi
  [[ -d "${destination}/.git" ]] && return 0
  git clone --depth 1 --single-branch --branch "${branch}" \
    "${repo_url}" "${destination}" || return 1
}

_ysyx_apply_patches() {
  local repo_dir="$1" patch_dir="$2" patch_file
  [[ -e "${repo_dir}/.git" ]] || return 0
  for patch_file in "${patch_dir}"/*.patch; do
    [[ -e "${patch_file}" ]] || continue
    if git -C "${repo_dir}" apply --check "${patch_file}" 2>/dev/null; then
      git -C "${repo_dir}" apply "${patch_file}" || return 1
    elif ! git -C "${repo_dir}" apply --reverse --check "${patch_file}" 2>/dev/null; then
      echo "Cannot apply ${patch_file} to ${repo_dir}" >&2
      return 1
    fi
  done
}

_ysyx_clone_latest_branch https://github.com/NJU-ProjectN/am-kernels.git ics2021 \
  "${YSYX_HOME}/am-kernels" || return 1
_ysyx_clone_latest_branch https://github.com/NJU-ProjectN/riscv-tests-am.git master \
  "${YSYX_HOME}/riscv-tests-am" || return 1
_ysyx_clone_latest_branch https://github.com/NJU-ProjectN/nvboard.git master \
  "${NVBOARD_HOME}" || return 1
_ysyx_clone_latest_branch https://github.com/OSCPU/yosys-sta.git master \
  "${YSYX_HOME}/yosys-sta" || return 1
_ysyx_clone_patch_repo https://github.com/OSCPU/ysyxSoC.git master \
  "${YSYX_HOME}/ysyxSoC" || return 1
# NPC 的 RTT 目标依赖 rt-thread-am
_ysyx_clone_patch_repo https://github.com/NJU-ProjectN/rt-thread-am.git master \
  "${YSYX_HOME}/rt-thread-am" || return 1

_ysyx_apply_patches "${YSYX_HOME}/ysyxSoC" "${YSYX_HOME}/patch/ysyxSoC" || return 1
_ysyx_apply_patches "${YSYX_HOME}/rt-thread-am" "${YSYX_HOME}/patch/rt-thread-am" || return 1

if [[ ! -x "${YSYX_HOME}/yosys-sta/bin/iEDA" ]] &&
    [[ ! -e "${YSYX_HOME}/yosys-sta/pdk/icsprout55" ]]; then
  GIT_CONFIG_COUNT=1 \
  GIT_CONFIG_KEY_0=url.https://github.com/.insteadOf \
  GIT_CONFIG_VALUE_0=git@github.com: \
    make -C "${YSYX_HOME}/yosys-sta" init || return 1
elif [[ ! -x "${YSYX_HOME}/yosys-sta/bin/iEDA" ]] ||
     [[ ! -d "${YSYX_HOME}/yosys-sta/pdk/icsprout55/.git" ]]; then
  echo "yosys-sta is only partially initialized; repair or remove that external directory." >&2
  return 1
fi

_ysyx_capstone_repo="${NEMU_HOME}/tools/capstone/repo"
if [[ ! -f "${_ysyx_capstone_repo}/include/capstone/capstone.h" ]]; then
  if [[ -e "${_ysyx_capstone_repo}" ]]; then
    echo "Refusing to replace incomplete Capstone path: ${_ysyx_capstone_repo}" >&2
    return 1
  fi
  _ysyx_capstone_api="https://api.github.com/repos/capstone-engine/capstone/releases?per_page=100"
  _ysyx_capstone_tag="$(curl -fsSL --retry 3 "${_ysyx_capstone_api}" | python3 -c '
import json
import sys

releases = json.load(sys.stdin)
unstable_markers = ("alpha", "beta", "rc")
stable = [
    release for release in releases
    if not release.get("draft")
    and not release.get("prerelease")
    and not any(marker in release.get("tag_name", "").lower() for marker in unstable_markers)
]
if not stable:
    raise SystemExit("No stable Capstone release found")
print(stable[0]["tag_name"])
')" || return 1
  git clone --depth 1 --branch "${_ysyx_capstone_tag}" \
    https://github.com/capstone-engine/capstone.git "${_ysyx_capstone_repo}" || return 1
fi
if [[ ! -f "${_ysyx_capstone_repo}/libcapstone.so.5" ]]; then
  make -C "${NEMU_HOME}/tools/capstone" || return 1
fi

if [[ ! -d "${YSYX_HOME}/rt-thread-am" ]]; then
  echo "Warning: rt-thread-am is not in the main repository; the NPC RTT target is unavailable." >&2
fi

# ysyxSoC 始终由上游仓库和本地补丁重建。不修改其 Makefile；
# dev-init 的 submodule URL 是 SSH 形式，使用临时 Git 配置改为 HTTPS。
if [[ ! -d "${YSYX_HOME}/ysyxSoC/rocket-chip/.git" ]] ||
    ! git -C "${YSYX_HOME}/ysyxSoC/rocket-chip" \
      apply --reverse --check ../patch/rocket-chip.patch 2>/dev/null; then
  GIT_CONFIG_COUNT=1 \
  GIT_CONFIG_KEY_0=url.https://github.com/.insteadOf \
  GIT_CONFIG_VALUE_0=git@github.com: \
    make -C "${YSYX_HOME}/ysyxSoC" dev-init || return 1
fi
make -C "${YSYX_HOME}/ysyxSoC" verilog || return 1

# NEMU / NPC 首次需一次性配置目标架构(ISA)，仅提示
if [[ ! -f "${NEMU_HOME}/.config" ]]; then
  echo "提示: 首次使用 NEMU/NPC 请先配置架构: (cd ${NEMU_HOME} && make menuconfig) 与 (cd ${NPC_HOME} && make menuconfig)" >&2
fi

echo "YSYX environment ready (temporary for this shell)."
echo "  YSYX_HOME=${YSYX_HOME}"
echo "  Verilator ${_ysyx_verilator_version}, Yosys ${_ysyx_yosys_version}"

unset _ysyx_setup_dir _ysyx_check_only _ysyx_dir _ysyx_missing_dirs
unset _ysyx_base_packages _ysyx_missing_packages _ysyx_pkg _ysyx_apt
unset _ysyx_toolchain_ok _ysyx_verilator_version _ysyx_yosys_version _ysyx_yosys_numeric
unset _ysyx_missing_repos
unset _ysyx_oss_current _ysyx_oss_api _ysyx_oss_info _ysyx_oss_tag
unset _ysyx_oss_prefix _ysyx_oss_archive _ysyx_oss_url
unset _ysyx_capstone_repo _ysyx_capstone_api _ysyx_capstone_tag
unset -f _ysyx_clone_latest_branch
unset -f _ysyx_clone_patch_repo _ysyx_apply_patches
