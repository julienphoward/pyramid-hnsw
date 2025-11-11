#!/usr/bin/env python3
import argparse, pandas as pd, matplotlib.pyplot as plt

ap = argparse.ArgumentParser()
ap.add_argument("--csv", required=True)
ap.add_argument("--out", default="sift1m_throughput_vs_recall.png")
ap.add_argument("--recall_col", default="Recall@10")
ap.add_argument("--throughput_col", default="Throughput(QPS)")
ap.add_argument("--group_col", default="BRANCH_K")
ap.add_argument("--annotate_col", default="efSearch")
ap.add_argument("--title", default="Throughput vs Recall@10 (SIFT1M, K=256 W=8 M=32)")
args = ap.parse_args()

df = pd.read_csv(args.csv)
for c in [args.recall_col, args.throughput_col, args.group_col, args.annotate_col]:
    if c not in df.columns: raise SystemExit(f"Missing column: {c}")

# sort for nicer lines
df = df.sort_values([args.group_col, args.recall_col])

fig = plt.figure(figsize=(7,4.5), dpi=150)
ax = plt.gca()

for gv, g in df.groupby(args.group_col):
    # draw a line only if ≥2 points
    if len(g) >= 2:
        ax.plot(g[args.recall_col], g[args.throughput_col], marker="o", linewidth=1.5, label=f"{args.group_col}={gv}")
    ax.scatter(g[args.recall_col], g[args.throughput_col], s=25)
    for _, r in g.iterrows():
        ax.annotate(f"ef={int(r[args.annotate_col])}",
                    (r[args.recall_col], r[args.throughput_col]),
                    xytext=(3,3), textcoords="offset points", fontsize=7)

ax.set_xlabel(args.recall_col)
ax.set_ylabel(args.throughput_col)
ax.set_title(args.title)
ax.grid(True, linestyle="--", linewidth=0.5, alpha=0.6)
ax.legend(title="Config", fontsize=8)
ax.get_yaxis().set_major_formatter(plt.FuncFormatter(lambda x, p: f"{int(x):,}"))
plt.tight_layout()
plt.savefig(args.out)
print("Saved:", args.out)

