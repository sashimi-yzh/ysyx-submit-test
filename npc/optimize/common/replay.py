import argparse
import json
import os
import subprocess
from pathlib import Path

from optimize.common.scan import read_json, write_json


PARAMETERS = {
    "branch": ("bht", "bht_entries", "btb", "sets", "ways", "policy", "pc_bits",
               "target_bits", "jal_btb", "jal_btb_entries"),
    "icache": ("sets", "ways", "block_bytes", "policy", "miss_head_cycles", "miss_beat_cycles"),
}


def replay(binary, config_path, result_path, trace=None, log=None):
    config = read_json(config_path)
    if trace is not None:
        config["trace"] = os.path.abspath(trace)
    trace_path = os.path.abspath(config_path.parent / config["trace"])
    parameters = config["parameters"]
    args = [json.dumps(parameters[key]) if isinstance(parameters[key], bool)
            else str(parameters[key]) for key in PARAMETERS[binary.name]]
    process = subprocess.run([binary, trace_path, *args], stdout=subprocess.PIPE, stderr=log,
                             text=True, check=True)
    metrics = {}
    for line in process.stdout.splitlines():
        name, value = line.split("\t")
        metrics[name] = json.loads(value)
    write_json(result_path, {"config": config, "metrics": metrics})


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", type=Path)
    parser.add_argument("config", type=Path)
    parser.add_argument("result", type=Path)
    parser.add_argument("trace", type=Path)
    args = parser.parse_args()
    replay(args.binary, args.config, args.result, args.trace)


if __name__ == "__main__":
    main()
