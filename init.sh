#!/bin/bash

cd "$(dirname "$0")" || exit

# usage: addenv env_name path
function addenv() {
  touch ~/.bashrc
  sed -i -e "/^export $1=.*/d" ~/.bashrc
  printf 'export %s=%q\n' "$1" "$(readlink -f "$2")" >> ~/.bashrc
  echo "By default this script will add environment variables into ~/.bashrc."
  echo "After that, please run 'source ~/.bashrc' to let these variables take effect."
  echo "If you use shell other than bash, please add these environment variables manually."
}

# usage: init repo branch directory trace [env]
# trace = true|false
function init() {
  if [ -d $3 ]; then
    echo "$3 is already initialized, skipping..."
    return
  fi

  while [ ! -d $3 ]; do
    git clone -b $2 git@github.com:$1.git $3
  done
  log="$1 `cd $3 && git log --oneline --no-abbrev-commit -n1`"$'\n'

  if [ $4 == "true" ] ; then
    rm -rf $3/.git
    git add -A $3
    git commit -am "$1 $2 initialized"$'\n\n'"$log"
  else
    sed -i -e "/^\/$3/d" .gitignore
    echo "/$3" >> .gitignore
    git add -A .gitignore
    git commit --no-verify --allow-empty -am "$1 $2 initialized without tracing"$'\n\n'"$log"
  fi

  if [ $5 ] ; then
    addenv $5 $3
  fi
}

function apply_patches() (
  local directory=$1 scratch
  local LC_ALL=C
  scratch=$(mktemp -d)
  trap 'rm -f "$scratch/index" "$scratch/series.diff"; rmdir "$scratch"' EXIT

  # Combine patches against the submodule HEAD before applying them to the worktree.
  export GIT_INDEX_FILE="$scratch/index"
  git -C "$directory" read-tree HEAD
  git -C "$directory" apply --cached --whitespace=nowarn "$PWD/patch/$directory/"*.patch
  git -C "$directory" diff --cached --binary --no-color --no-ext-diff --no-textconv \
    --src-prefix=a/ --dst-prefix=b/ HEAD > "$scratch/series.diff"
  unset GIT_INDEX_FILE

  git -C "$directory" apply --reverse --check "$scratch/series.diff" 2>/dev/null ||
    git -C "$directory" apply --whitespace=nowarn "$scratch/series.diff"
)

function init_spike() {
  git submodule update --init --recursive --depth 1 -- spike && apply_patches spike
}

function install_fceux_rom() {
  compgen -G 'fceux-am/nes/rom/*.nes' > /dev/null && return 0

  echo "Installing Double Action Blaster Guys for FCEUX..."
  python3 - <<'PY'
from io import BytesIO
from urllib.request import urlopen
from zipfile import ZipFile

with urlopen("https://novasquirrel.com/dl/DABG.zip") as response, ZipFile(BytesIO(response.read())) as archive:
    archive.extract("dabg.nes", "fceux-am/nes/rom")
PY
}

function init_sv2v() {
  local tools="${BUILD_DIR:-$PWD/npc/build}/tools"
  local archive="$tools/sv2v-Linux.zip"
  local binary="$tools/sv2v-Linux/sv2v"
  if [ -x "$binary" ]; then
    echo "sv2v is already initialized, skipping..."
  else
    mkdir -p "$tools" &&
      curl -fsSL https://github.com/zachjs/sv2v/releases/download/v0.0.13/sv2v-Linux.zip -o "$archive.tmp" &&
      mv "$archive.tmp" "$archive" &&
      "${PYTHON:-python3}" -m zipfile -e "$archive" "$tools" &&
      chmod +x "$binary"
  fi
}

case $1 in
  "")
    set -e
    git -c url.https://github.com/.insteadOf=git@github.com: \
      submodule update --init --recursive --depth 1 -- rt-thread-am ysyxSoC
    git submodule update --init --depth 1 -- am-kernels fceux-am nvboard yosys-sta
    apply_patches rt-thread-am
    apply_patches ysyxSoC
    init_spike
    make -C "$PWD/ysyxSoC" dev-init

    install_fceux_rom
    if [ ! -x yosys-sta/bin/iEDA ] || [ ! -d yosys-sta/pdk/nangate45 ]; then
      make -C "$PWD/yosys-sta" init
      if [ ! -x yosys-sta/bin/iEDA ] || [ ! -d yosys-sta/pdk/nangate45 ]; then
        echo "yosys-sta initialization failed" >&2
        exit 1
      fi
    fi
    init_sv2v

    addenv YSYX_HOME .
    addenv NEMU_HOME nemu
    addenv AM_HOME abstract-machine
    addenv NPC_HOME npc
    addenv NVBOARD_HOME nvboard
    ;;
  nemu)
    init NJU-ProjectN/nemu ics2024 nemu true NEMU_HOME
    ;;
  abstract-machine)
    init NJU-ProjectN/abstract-machine ics2024 abstract-machine true AM_HOME
    git submodule update --init --depth 1 -- fceux-am && install_fceux_rom
    ;;
  am-kernels)
    git submodule update --init --depth 1 -- am-kernels
    ;;
  nanos-lite)
    init NJU-ProjectN/nanos-lite ics2021 nanos-lite true
    ;;
  navy-apps)
    init NJU-ProjectN/navy-apps ics2024 navy-apps true NAVY_HOME
    ;;
  nvboard)
    git submodule update --init --depth 1 -- nvboard && addenv NVBOARD_HOME nvboard
    ;;
  spike)
    set -e
    init_spike
    ;;
  sv2v)
    init_sv2v
    ;;
  npc-chisel)
    if [ -d npc/playground ]; then
      echo "chisel repo is already initialized, skipping..."
    else
      rm -rf npc
      init OSCPU/chisel-playground master npc true NPC_HOME
    fi
    ;;
  npc)
    addenv NPC_HOME npc
    ;;
  *)
    echo "Invalid input..."
    exit
    ;;
esac
