"""在触发器预算范围内枚举 BTB、独立 JAL BTB 和 Bimodal BHT，只输出 JSON。"""

from itertools import product

from optimize.common.scan import argument_parser, powers_of_two, write_scan


def storage_bits(point):
    entries = point["sets"] * point["ways"]
    replacement = point["sets"] if point["policy"] == "rr" else entries
    # 跳转目标最低位固定为零，按实际保存的位数计入预算。
    target_bits = point["target_bits"] - 1
    entry_bits = 1 + point["pc_bits"] + target_bits
    bits = (entries * (entry_bits + (not point["jal_btb"]))
            + replacement * (point["ways"] - 1).bit_length() + 2 * point["bht_entries"])
    if point["jal_btb"]:
        jal_entries = point["jal_btb_entries"]
        jal_replacement = 1 if point["policy"] == "rr" else jal_entries
        bits += jal_entries * entry_bits + jal_replacement * (jal_entries - 1).bit_length()
    return bits


def configurations(args):
    limit = args.ff_max // (min(args.pc_bits) + min(args.target_bits))
    jal_tables = [(bool(separate), count)
                  for separate in args.jal_btb
                  for count in (args.jal_btb_entries if separate else [0])]
    for sets in powers_of_two(limit):
        for ways in powers_of_two(min(limit // sets, args.ways_max)):
            if ways < 2:
                continue
            for bht_entries in powers_of_two(args.ff_max // 2):
                if bht_entries < 2:
                    continue
                # PC 标签至少要覆盖 BTB 组索引和 BHT 计数器索引。
                pc_min = max((sets - 1).bit_length(), (bht_entries - 1).bit_length())
                for policy, pc_bits, target_bits, (jal_btb, jal_entries) in product(
                        args.policies, args.pc_bits, args.target_bits, jal_tables):
                    if pc_bits < pc_min:
                        continue
                    point = dict(bht="bimodal", bht_entries=bht_entries, btb="table", sets=sets, ways=ways,
                                 policy=policy, pc_bits=pc_bits, target_bits=target_bits,
                                 jal_btb=jal_btb, jal_btb_entries=jal_entries)
                    if args.ff_min <= storage_bits(point) <= args.ff_max:
                        yield point


def main(argv=None):
    parser = argument_parser(__doc__)
    parser.add_argument("--ff-min", type=int, default=96, help="总触发器位数下限（含 BTB、替换状态和 BHT）")
    parser.add_argument("--ff-max", type=int, default=192, help="总触发器位数上限")
    parser.add_argument("--ways-max", type=int, default=16)
    parser.add_argument("--policies", nargs="+", choices=["rr", "lru"], default=["rr"])
    parser.add_argument("--jal-btb", nargs="+", type=int, choices=[0, 1], default=[0, 1],
                        help="JAL 是否使用独立全相联 BTB：0 共用，1 独立；默认同时扫描")
    parser.add_argument("--jal-btb-entries", nargs="+", type=int, default=[1, 2], metavar="N",
                        help="独立 JAL BTB 的候选表项数，沿用 BTB 替换策略和位宽；共用时忽略")
    parser.add_argument("--pc-bits", nargs="+", type=int, choices=range(1, 31), metavar="N",
                        default=[8, 10, 12, 14], help="PC 标签候选位宽，1..30")
    parser.add_argument("--target-bits", nargs="+", type=int, choices=range(2, 33), metavar="N",
                        default=[8, 10, 12, 14, 16], help="目标地址候选位宽，2..32")
    args = parser.parse_args(argv)
    write_scan(args, configurations(args), {
        "title": "分支预测：存储成本与误预测", "x": "total_ff", "y": "mpki",
        "color": "bht_entries", "shape": "pc_bits",
        "labels": {"total_ff": "总逻辑触发器", "mpki": "每千条指令误预测数", "bht_entries": "BHT 项数"}})


if __name__ == "__main__":
    main()
