import pandas as pd, matplotlib.pyplot as plt

df = pd.read_csv("results.csv")
R, Q = "Recall@10", "Throughput(QPS)"

# --- Option A: best ef per BRANCH_K ---
best_per_bk = (
    df.sort_values(Q, ascending=False)
      .groupby("BRANCH_K", as_index=False)
      .first()
      .sort_values(R)
)

plt.figure(figsize=(6,4), dpi=150)
plt.plot(best_per_bk[R], best_per_bk[Q], "-o", label="Pyramid (best ef per BRANCH_K)")
for _, r in best_per_bk.iterrows():
    plt.annotate(f"BK={int(r['BRANCH_K'])}",
                 (r[R], r[Q]),
                 xytext=(3,3), textcoords="offset points", fontsize=7)
plt.xlabel("Recall@10")
plt.ylabel("Throughput (QPS)")
plt.title("Throughput vs Recall@10 (best ef per BRANCH_K)")
plt.grid(True, linestyle="--", alpha=0.5)
plt.legend()
plt.tight_layout()
plt.savefig("sift1m_best_bk.png")

# --- Option B: Pareto frontier (global best tradeoff) ---
pts = df[[R, Q]].dropna().values.tolist()
keep = []
for i, (ri, qi) in enumerate(pts):
    dominated = False
    for j, (rj, qj) in enumerate(pts):
        if j == i: 
            continue
        if (rj >= ri and qj >= qi) and (rj > ri or qj > qi):
            dominated = True
            break
    if not dominated:
        keep.append((ri, qi))

front = pd.DataFrame(keep, columns=[R, Q]).sort_values(R)
plt.figure(figsize=(6,4), dpi=150)
plt.plot(front[R], front[Q], "-o", label="Pyramid (Pareto frontier)")
plt.xlabel("Recall@10")
plt.ylabel("Throughput (QPS)")
plt.title("Throughput vs Recall@10 (Pareto Frontier)")
plt.grid(True, linestyle="--", alpha=0.5)
plt.legend()
plt.tight_layout()
plt.savefig("sift1m_pareto.png")
print("Saved: sift1m_best_bk.png, sift1m_pareto.png")

