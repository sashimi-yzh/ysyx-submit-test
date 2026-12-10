"""参数生成脚本共用的文件布局；不解释任何模型参数。"""

import argparse
import json
import os
from pathlib import Path


def read_json(path):
    with Path(path).open(encoding="utf-8") as handle:
        return json.load(handle)


def write_json(path, data):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2, allow_nan=False) + "\n", encoding="utf-8")


def powers_of_two(limit):
    value = 1
    while value <= limit:
        yield value
        value *= 2


def argument_parser(description):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument("trace", type=Path)
    parser.add_argument("simulator", type=Path)
    parser.add_argument("out", type=Path)
    return parser


def write_scan(args, parameters, plot):
    directory = args.out.resolve()
    jobs = []
    for point in parameters:
        name = f"{len(jobs):04d}"
        config = f"configs/{name}.json"
        write_json(directory / config, {"trace": str(args.trace.resolve()), "parameters": point})
        jobs.append({"config": config, "result": f"results/{name}.json"})
        plot.setdefault("filters", list(point))
    manifest = {"simulator": os.path.relpath(args.simulator.resolve(), directory),
                "jobs": jobs, "plot": plot}
    write_json(directory / "scan.json", manifest)
    print(f"generated {len(jobs)} configs: {directory / 'scan.json'}")
