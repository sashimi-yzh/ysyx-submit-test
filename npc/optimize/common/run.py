"""并行执行 scan.json 中的配置。"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from optimize.common.replay import replay
from optimize.common.scan import read_json


def run(scan_path, workers):
    scan_path = Path(scan_path).resolve()
    directory = scan_path.parent
    scan = read_json(scan_path)
    binary = (directory / scan["simulator"]).resolve()
    jobs = scan["jobs"]
    log_dir = directory / "logs"
    log_dir.mkdir(parents=True, exist_ok=True)

    def execute(item):
        index, job = item
        config = directory / job["config"]
        result = directory / job["result"]
        with (log_dir / f"{index:04d}.log").open("w", encoding="utf-8") as log:
            replay(binary, config, result, log=log)
        return job["config"]

    with ThreadPoolExecutor(max_workers=workers) as pool:
        for count, config in enumerate(pool.map(execute, enumerate(jobs)), 1):
            print(f"[{count}/{len(jobs)}] {config}")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scan", type=Path)
    parser.add_argument("--jobs", type=int, default=4)
    args = parser.parse_args(argv)
    run(args.scan, args.jobs)


if __name__ == "__main__":
    main()
