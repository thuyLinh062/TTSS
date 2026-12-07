
#!/usr/bin/env python3
# -*- coding: utf-8 -*-

import argparse
import csv
import statistics
import sys
from collections import defaultdict

try:
    import matplotlib
    matplotlib.use("Agg")  # không cần màn hình, chỉ xuất file
    import matplotlib.pyplot as plt
except ImportError:
    sys.exit("Lỗi: cần cài matplotlib trước (pip install matplotlib)")


def load_rows(csv_path):
    rows = []
    with open(csv_path, newline="", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        for r in reader:
            rows.append({
                "N": int(r["N"]),
                "threads": int(r["threads"]),
                "run": int(r["run"]),
                "seq_time": float(r["seq_time"]),
                "omp_time": float(r["omp_time"]),
                "speedup": float(r["speedup"]),
                "efficiency_percent": float(r["efficiency_percent"]),
            })
    return rows


def aggregate(rows):
    """Trả về:
    seq_median[N]                      -> thời gian tuần tự (median) theo N
    omp_time_median[(N, threads)]      -> thời gian OpenMP (median)
    speedup_median[(N, threads)]       -> speedup (median)
    efficiency_median[(N, threads)]    -> efficiency % (median)
    """
    seq_by_N = defaultdict(dict)  # N -> {run: seq_time}
    omp_time_by = defaultdict(list)
    speedup_by = defaultdict(list)
    efficiency_by = defaultdict(list)

    for r in rows:
        seq_by_N[r["N"]][r["run"]] = r["seq_time"]
        key = (r["N"], r["threads"])
        omp_time_by[key].append(r["omp_time"])
        speedup_by[key].append(r["speedup"])
        efficiency_by[key].append(r["efficiency_percent"])

    seq_median = {N: statistics.median(d.values()) for N, d in seq_by_N.items()}
    omp_time_median = {k: statistics.median(v) for k, v in omp_time_by.items()}
    speedup_median = {k: statistics.median(v) for k, v in speedup_by.items()}
    efficiency_median = {k: statistics.median(v) for k, v in efficiency_by.items()}

    return seq_median, omp_time_median, speedup_median, efficiency_median


def plot_time_vs_N(sizes, threads_list, seq_median, omp_time_median, out_dir):
    plt.figure(figsize=(7, 5))
    plt.plot(sizes, [seq_median[N] for N in sizes], marker="o", label="Sequential")
    for p in threads_list:
        ys = [omp_time_median.get((N, p)) for N in sizes]
        if any(y is not None for y in ys):
            plt.plot(sizes, ys, marker="o", label=f"OpenMP {p} thread")
    plt.xlabel("N (số phần tử mỗi vector)")
    plt.ylabel("Thời gian tính toán - median (s)")
    plt.title("Thời gian tính toán theo kích thước dữ liệu N")
    plt.xscale("log")
    plt.yscale("log")
    plt.grid(True, which="both", ls="--", alpha=0.4)
    plt.legend()
    plt.tight_layout()
    path = f"{out_dir}/time_vs_N.png"
    plt.savefig(path, dpi=150)
    plt.close()
    print(f"Đã lưu: {path}")


def plot_speedup_vs_threads(sizes, threads_list, speedup_median, out_dir):
    plt.figure(figsize=(7, 5))
    for N in sizes:
        ys = [speedup_median.get((N, p)) for p in threads_list]
        plt.plot(threads_list, ys, marker="o", label=f"N = {N:,}")
    plt.plot(threads_list, threads_list, linestyle="--", color="gray", label="Speedup lý tưởng")
    plt.xlabel("Số lượng thread")
    plt.ylabel("Speedup (lần) - median")
    plt.title("Speedup theo số lượng thread")
    plt.grid(True, ls="--", alpha=0.4)
    plt.legend()
    plt.tight_layout()
    path = f"{out_dir}/speedup_vs_threads.png"
    plt.savefig(path, dpi=150)
    plt.close()
    print(f"Đã lưu: {path}")


def plot_efficiency_vs_threads(sizes, threads_list, efficiency_median, out_dir):
    plt.figure(figsize=(7, 5))
    for N in sizes:
        ys = [efficiency_median.get((N, p)) for p in threads_list]
        plt.plot(threads_list, ys, marker="o", label=f"N = {N:,}")
    plt.axhline(100.0, linestyle="--", color="gray", label="Efficiency lý tưởng (100%)")
    plt.xlabel("Số lượng thread")
    plt.ylabel("Efficiency (%) - median")
    plt.title("Efficiency theo số lượng thread")
    plt.grid(True, ls="--", alpha=0.4)
    plt.legend()
    plt.tight_layout()
    path = f"{out_dir}/efficiency_vs_threads.png"
    plt.savefig(path, dpi=150)
    plt.close()
    print(f"Đã lưu: {path}")


def main():
    parser = argparse.ArgumentParser(description="Vẽ biểu đồ từ benchmark_raw.csv (TTSS1)")
    parser.add_argument("--csv", default="benchmark_raw.csv", help="Đường dẫn file CSV đầu vào")
    parser.add_argument("--out", default="plots", help="Thư mục xuất ảnh PNG")
    args = parser.parse_args()

    import os
    os.makedirs(args.out, exist_ok=True)

    rows = load_rows(args.csv)
    if not rows:
        sys.exit(f"Lỗi: không đọc được dữ liệu từ {args.csv}")

    sizes = sorted(set(r["N"] for r in rows))
    threads_list = sorted(set(r["threads"] for r in rows))

    seq_median, omp_time_median, speedup_median, efficiency_median = aggregate(rows)

    plot_time_vs_N(sizes, threads_list, seq_median, omp_time_median, args.out)
    plot_speedup_vs_threads(sizes, threads_list, speedup_median, args.out)
    plot_efficiency_vs_threads(sizes, threads_list, efficiency_median, args.out)


if __name__ == "__main__":
    main()
