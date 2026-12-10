"""读取原始 JSON 配置和结果，生成模型无关、可离线打开的交互散点图。"""

import argparse
import csv
import json
from pathlib import Path

from optimize.common.scan import read_json

COMMON = Path(__file__).parent


def load_rows(scan_path):
    scan_path = Path(scan_path).resolve()
    directory = scan_path.parent
    scan = read_json(scan_path)
    rows = []
    for job in scan["jobs"]:
        result = read_json(directory / job["result"])
        rows.append({"id": Path(job["config"]).stem,
                     **result["config"]["parameters"], **result["metrics"]})
    return scan["plot"], rows


def write_report(path, settings, rows):
    path = Path(path)
    fields = list(dict.fromkeys(key for row in rows for key in row))
    # 转义小于号，防止数据提前结束 HTML 中的脚本标签。
    payload = json.dumps({"plot": settings, "fields": fields, "rows": rows},
                         ensure_ascii=False, allow_nan=False).replace("<", "\\u003c")
    page = (COMMON / "plot.html").read_text(encoding="utf-8")
    page = page.replace("__DATA__", payload).replace("__SCRIPT__", (COMMON / "plot.js").read_text(encoding="utf-8"))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(page, encoding="utf-8")
    with path.with_suffix(".csv").open("w", encoding="utf-8", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scan", type=Path)
    parser.add_argument("--out", type=Path, help="默认写入 scan.json 同目录的 report.html")
    args = parser.parse_args(argv)
    settings, rows = load_rows(args.scan)
    output = args.out or args.scan.parent / "report.html"
    write_report(output, settings, rows)
    csv_path = output.with_suffix(".csv")
    print(f"report: {output}; table: {csv_path}")


if __name__ == "__main__":
    main()
