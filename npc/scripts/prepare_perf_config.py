#!/usr/bin/env python3

import sys
from pathlib import Path


CONFIG_TEXT = """\
CONFIG_TARGET_SOC=y
# CONFIG_TARGET_NPC is not set
CONFIG_SOC_BATCH=y
CONFIG_SOC_STATISTICS=y
# CONFIG_SOC_DIFFTEST is not set
# CONFIG_SOC_NVBOARD is not set
"""


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} OUTPUT_CONFIG", file=sys.stderr)
        return 2

    output = Path(sys.argv[1])
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(CONFIG_TEXT, encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
