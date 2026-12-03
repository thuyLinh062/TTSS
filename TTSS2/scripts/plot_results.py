#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
plot_results.py — Ve bieu do tu benchmark_raw.csv cua TTSS2 (tan cong tu dien SHA-256).

Yeu cau: pip install matplotlib

Cach dung:
    python scripts/plot_results.py
    python scripts/plot_results.py --csv benchmark_raw.csv --out plots

Script nay doc file CSV do test_benchmark.exe sinh ra (cot:
N,threads,run,seq_time,omp_time,speedup,efficiency_percent,omp_result,correct;
trong do N la so tu trong wordlist, omp_result la vi tri tim thay/-1),
tong hop (median) theo tung cap (N, threads) tren nhieu lan chay, roi xuat 3
loai bieu do PNG vao thu muc --out:
    1) time_vs_N.png          : thoi gian tan cong (median) theo N
    2) speedup_vs_threads.png : speedup (median) theo so thread, 1 duong/N
    3) efficiency_vs_threads.png : efficiency (median, %) theo so thread, 1 duong/N
"""

import argparse
import csv
import statistics
import sys
from collections import defaultdict

try:
    import matplotlib
    matplotlib.use("Agg")  # khong can man hinh, chi xuat file
    import matplotlib.pyplot as plt
except ImportError:
    sys.exit("Loi: can cai matplotlib truoc (pip install matplotlib)")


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
    """Tra ve:
    seq_median[N]                      -> thoi gian tuan tu (median) theo N
    omp_time_median[(N, threads)]      -> thoi gian OpenMP (median)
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
    plt.xlabel("N (so tu trong wordlist)")
    plt.ylabel("Thoi gian tinh toan - median (s)")
    plt.title("Thoi gian tan cong theo kich thuoc wordlist N")
    plt.xscale("log")
    plt.yscale("log")
    plt.grid(True, which="both", ls="--", alpha=0.4)
    plt.legend()
    plt.tight_layout()
    path = f"{out_dir}/time_vs_N.png"
    plt.savefig(path, dpi=150)
    plt.close()
    print(f"Da luu: {path}")


def plot_speedup_vs_threads(sizes, threads_list, speedup_median, out_dir):
    plt.figure(figsize=(7, 5))
    for N in sizes:
        ys = [speedup_median.get((N, p)) for p in threads_list]
        plt.plot(threads_list, ys, marker="o", label=f"N = {N:,}")
    plt.plot(threads_list, threads_list, linestyle="--", color="gray", label="Speedup ly tuong")
    plt.xlabel("So luong thread")
    plt.ylabel("Speedup (lan) - median")
    plt.title("Speedup theo so luong thread")
    plt.grid(True, ls="--", alpha=0.4)
    plt.legend()
    plt.tight_layout()
    path = f"{out_dir}/speedup_vs_threads.png"
    plt.savefig(path, dpi=150)
    plt.close()
    print(f"Da luu: {path}")


def plot_efficiency_vs_threads(sizes, threads_list, efficiency_median, out_dir):
    plt.figure(figsize=(7, 5))
    for N in sizes:
        ys = [efficiency_median.get((N, p)) for p in threads_list]
        plt.plot(threads_list, ys, marker="o", label=f"N = {N:,}")
    plt.axhline(100.0, linestyle="--", color="gray", label="Efficiency ly tuong (100%)")
    plt.xlabel("So luong thread")
    plt.ylabel("Efficiency (%) - median")
    plt.title("Efficiency theo so luong thread")
    plt.grid(True, ls="--", alpha=0.4)
    plt.legend()
    plt.tight_layout()
    path = f"{out_dir}/efficiency_vs_threads.png"
    plt.savefig(path, dpi=150)
    plt.close()
    print(f"Da luu: {path}")


def main():
    parser = argparse.ArgumentParser(description="Ve bieu do tu benchmark_raw.csv (TTSS2)")
    parser.add_argument("--csv", default="benchmark_raw.csv", help="Duong dan file CSV dau vao")
    parser.add_argument("--out", default="plots", help="Thu muc xuat anh PNG")
    args = parser.parse_args()

    import os
    os.makedirs(args.out, exist_ok=True)

    rows = load_rows(args.csv)
    if not rows:
        sys.exit(f"Loi: khong doc duoc du lieu tu {args.csv}")

    sizes = sorted(set(r["N"] for r in rows))
    threads_list = sorted(set(r["threads"] for r in rows))

    seq_median, omp_time_median, speedup_median, efficiency_median = aggregate(rows)

    plot_time_vs_N(sizes, threads_list, seq_median, omp_time_median, args.out)
    plot_speedup_vs_threads(sizes, threads_list, speedup_median, args.out)
    plot_efficiency_vs_threads(sizes, threads_list, efficiency_median, args.out)


if __name__ == "__main__":
    main()