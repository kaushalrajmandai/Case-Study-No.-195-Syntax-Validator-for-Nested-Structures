"""Reads results/raw.jsonl (written by ./benchmark) and makes tables + figures.
Plotting only: all measurements come from the C++ program."""
import json, math
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

R = [json.loads(l) for l in open("results/raw.jsonl")]
env = next(r for r in R if r["type"] == "env")
runs = [r for r in R if r["type"] == "run"]
COL = {"parser": "#1d4ed8", "simple_stack": "#d97706", "counter": "#7a7a7a"}
NAME = {"parser": "Context-aware parser", "simple_stack": "Simple stack", "counter": "Counter"}
WL = ["random", "deep", "flat", "string_heavy"]
WLN = {"random": "random nested", "deep": "deep nesting", "flat": "flat", "string_heavy": "string-heavy"}
APP = ["counter", "simple_stack", "parser"]
SIZES = sorted({r["n"] for r in runs if r["workload"] == "random"})

def get(w, a, n_target):
    c = [r for r in runs if r["workload"] == w and r["approach"] == a]
    return min(c, key=lambda r: abs(r["n"] - n_target))

def human(b):
    if b < 1024: return f"{b} B"
    if b < 1024**2: return f"{b/1024:.1f} KB"
    return f"{b/1024**2:.1f} MB"

plt.rcParams.update({"font.size": 10, "axes.spines.top": False, "axes.spines.right": False})

# ---- fig runtime
fig, axs = plt.subplots(1, 2, figsize=(9, 3.6))
for ax, w in zip(axs, ["random", "deep"]):
    for a in APP:
        pts = sorted((r["n"], r["median_ms"]) for r in runs if r["workload"] == w and r["approach"] == a)
        ax.loglog(*zip(*pts), "o-", color=COL[a], label=NAME[a], ms=4)
    ax.set_title(WLN[w] + " (valid input)"); ax.set_xlabel("input size (characters)"); ax.set_ylabel("median time (ms)")
    ax.grid(alpha=.25, which="both")
axs[0].legend(frameon=False, fontsize=8)
fig.tight_layout(); fig.savefig("results/fig_runtime.png", dpi=160); plt.close(fig)

# ---- fig memory
fig, ax = plt.subplots(figsize=(5.2, 3.6))
for a, ls in (("simple_stack", "s--"), ("parser", "o-")):
    pts = sorted((r["n"], r["peak_bytes"]) for r in runs if r["workload"] == "deep" and r["approach"] == a)
    ax.loglog(*zip(*pts), ls, color=COL[a], label=NAME[a] + " (deep)", ms=4)
pts = sorted((r["n"], max(r["peak_bytes"], 1)) for r in runs if r["workload"] == "random" and r["approach"] == "parser")
ax.loglog(*zip(*pts), "^:", color="#0f766e", label="Parser (random, depth<=50)", ms=4)
ax.set_xlabel("input size (characters)"); ax.set_ylabel("peak heap bytes during the call")
ax.set_title("Extra memory follows depth, not length"); ax.legend(frameon=False, fontsize=8); ax.grid(alpha=.25, which="both")
fig.tight_layout(); fig.savefig("results/fig_memory.png", dpi=160); plt.close(fig)

# ---- accuracy
acc = [r for r in R if r["type"] == "accuracy"]
CORP = ["A", "B", "C"]
CN = {"A": "A: no quotes", "B": "B: quotes/escapes", "C": "C: mutated configs"}
def accfig(path, size):
    fig, ax = plt.subplots(figsize=size)
    w = 0.26
    for i, a in enumerate(APP):
        vals = [100 * next(r for r in acc if r["corpus"] == c and r["approach"] == a)["exact_correct"] / next(r for r in acc if r["corpus"] == c and r["approach"] == a)["total"] for c in CORP]
        bars = ax.bar(np.arange(3) + (i - 1) * w, vals, w, color=COL[a], label=NAME[a])
        for b, v in zip(bars, vals): ax.text(b.get_x() + b.get_width() / 2, v + 1.5, f"{v:.0f}%", ha="center", fontsize=8)
    ax.set_xticks(range(3)); ax.set_xticklabels([CN[c] for c in CORP]); ax.set_ylim(0, 120); ax.set_yticks([0, 25, 50, 75, 100])
    ax.set_ylabel("exactly right vs oracle (%)"); ax.legend(frameon=False, fontsize=8, ncol=3, loc="upper center")
    fig.tight_layout(); fig.savefig(path, dpi=160); plt.close(fig)
accfig("results/fig_accuracy.png", (7, 3.8)); accfig("results/slide_accuracy.png", (6.2, 3.6))

# ---- early exit
early = [r for r in R if r["type"] == "early"]
fig, ax = plt.subplots(figsize=(5.2, 3.6))
labs = [e["label"] for e in early]; vals = [e["median_ms"] for e in early]
b = ax.bar(labs, vals, color=COL["parser"])
for bb, v in zip(b, vals): ax.text(bb.get_x() + bb.get_width() / 2, v + 0.5, f"{v:.2f} ms" if v >= .01 else "<0.01 ms", ha="center", fontsize=8)
ax.set_ylabel("median time (ms), 10M chars"); ax.set_xlabel("where the stray ')' is (none = valid input)")
ax.set_title("Early exit: cost follows the error position")
fig.tight_layout(); fig.savefig("results/fig_early_exit.png", dpi=160); plt.close(fig)

# ---- stack variants
sv = [r for r in R if r["type"] == "stackvar"]
fig, axs = plt.subplots(1, 2, figsize=(8, 3.4))
VC = {"vector": "#1d4ed8", "deque": "#0f766e", "list": "#b91c1c"}
for ax, w in zip(axs, ["random", "deep"]):
    d = [r for r in sv if r["workload"] == w]
    bars = ax.bar([r["variant"] for r in d], [r["median_ms"] for r in d], color=[VC[r["variant"]] for r in d])
    for bb, r in zip(bars, d): ax.text(bb.get_x() + bb.get_width() / 2, r["median_ms"], f'{r["median_ms"]:.1f}', ha="center", va="bottom", fontsize=8)
    ax.set_title(WLN[w] + ", 1M chars"); ax.set_ylabel("median time (ms)")
fig.tight_layout(); fig.savefig("results/fig_stacks.png", dpi=160); plt.close(fig)

# ---- slide runtime (one panel)
fig, ax = plt.subplots(figsize=(6.2, 3.6))
for a in ("simple_stack", "parser"):
    pts = sorted((r["n"], r["median_ms"]) for r in runs if r["workload"] == "random" and r["approach"] == a)
    ax.loglog(*zip(*pts), "o-", color=COL[a], label=NAME[a], ms=4)
ax.set_xlabel("input size (characters)"); ax.set_ylabel("median time (ms)"); ax.legend(frameon=False, fontsize=8); ax.grid(alpha=.25, which="both")
fig.tight_layout(); fig.savefig("results/slide_runtime.png", dpi=160); plt.close(fig)

# ---- tables
md = []
md.append(f"Compiler: {env['compiler']}  flags: {env['flags']}\n")
md.append("## Table 1 - median runtime (ms), valid inputs\n")
md.append("| workload | size | counter | simple stack | parser |\n|---|---|---|---|---|")
for w in WL:
    for n in (1000000, 10000000):
        cells = []
        for a in APP:
            r = get(w, a, n)
            t = f"{r['median_ms']:.3f}" if r["median_ms"] >= .001 else "<0.001"
            cells.append(t + ("" if r["ok"] else " (WRONG verdict)"))
        md.append(f"| {WLN[w]} | {get(w,'parser',n)['n']:,} | " + " | ".join(cells) + " |")
md.append("\n## Table 2 - peak extra heap memory during one call\n")
md.append("| workload | size | simple stack | parser | max depth |\n|---|---|---|---|---|")
for w in WL:
    for n in (1000000, 10000000):
        s, p = get(w, "simple_stack", n), get(w, "parser", n)
        md.append(f"| {WLN[w]} | {p['n']:,} | {human(s['peak_bytes'])}{'' if s['ok'] else ' (stopped early)'} | {human(p['peak_bytes'])} | {p['max_depth']:,} |")
md.append("\n## Table 3 - operation counts (parser), 1M chars\n")
md.append("| workload | chars examined | pushes | pops | comparisons | max depth |\n|---|---|---|---|---|---|")
for w in WL:
    p = get(w, "parser", 1000000)
    md.append(f"| {WLN[w]} | {p['chars']:,} | {p['pushes']:,} | {p['pops']:,} | {p['comparisons']:,} | {p['max_depth']:,} |")
md.append("\n## Table 4 - accuracy against the oracle\n")
md.append("| corpus | inputs (valid) | approach | right valid/invalid verdict | exactly right (verdict + error type + index) |\n|---|---|---|---|---|")
for c in CORP:
    for a in APP:
        r = next(x for x in acc if x["corpus"] == c and x["approach"] == a)
        md.append(f"| {CN[c]} | {r['total']:,} ({r['valid']:,}) | {NAME[a]} | {r['verdict_correct']:,} ({100*r['verdict_correct']/r['total']:.1f}%) | {r['exact_correct']:,} ({100*r['exact_correct']/r['total']:.1f}%) |")
md.append("\n## Table 5 - early exit, parser, ~10M chars\n")
md.append("| stray ')' at | error index | chars examined | median ms |\n|---|---|---|---|")
for e in early:
    md.append(f"| {e['label']} | {e['error_index']:,} | {e['chars']:,} | {e['median_ms']:.3f} |")
md.append("\n## Table 6 - stack representation, 1M chars\n")
md.append("| workload | vector | deque | linked list |\n|---|---|---|---|")
for w in ("random", "deep"):
    d = {r["variant"]: r for r in sv if r["workload"] == w}
    md.append(f"| {WLN[w]} | " + " | ".join(f"{d[v]['median_ms']:.2f} ms, {human(d[v]['peak_bytes'])}" for v in ("vector", "deque", "list")) + " |")
md.append("\n## Table 7 - fitted scaling exponent (time ~ n^k, sizes 10^4 to 10^7)\n")
md.append("| workload | parser k | simple stack k |\n|---|---|---|")
exps = {}
for w in WL:
    row = []
    for a in ("parser", "simple_stack"):
        pts = [(r["n"], r["median_ms"]) for r in runs if r["workload"] == w and r["approach"] == a and r["n"] >= 10000]
        if all(r["ok"] for r in runs if r["workload"] == w and r["approach"] == a):
            k = np.polyfit(np.log([p[0] for p in pts]), np.log([p[1] for p in pts]), 1)[0]
            row.append(f"{k:.2f}"); exps[(w, a)] = k
        else:
            row.append("n/a (stops early)")
    md.append(f"| {WLN[w]} | {row[0]} | {row[1]} |")
open("results/tables.md", "w").write("\n".join(md) + "\n")
json.dump({"env": env, "runs": runs, "early": early, "accuracy": acc, "stackvar": sv,
           "exponents": {f"{w}/{a}": k for (w, a), k in exps.items()}}, open("results/results.json", "w"), indent=1)
print("\n".join(md))
