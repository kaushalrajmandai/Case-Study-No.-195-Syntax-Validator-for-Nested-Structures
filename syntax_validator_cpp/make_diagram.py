"""Flowchart of parse_validate  ->  results/fig_flowchart.png"""
import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, Polygon

fig, ax = plt.subplots(figsize=(12, 6.6))
ax.set_xlim(0, 24); ax.set_ylim(0, 13); ax.axis("off")
BLUE = dict(fc="#eef2ff", ec="#1d4ed8")
ERR = dict(fc="#fee2e2", ec="#b91c1c")
GOOD = dict(fc="#dcfce7", ec="#15803d")

def box(x, y, w, h, text, style=BLUE):
    ax.add_patch(FancyBboxPatch((x - w/2, y - h/2), w, h, boxstyle="round,pad=0.05", lw=1.2, **style))
    ax.text(x, y, text, ha="center", va="center", fontsize=8.5)

def diamond(x, y, w, h, text):
    ax.add_patch(Polygon([(x, y+h/2), (x+w/2, y), (x, y-h/2), (x-w/2, y)], fc="#fff7ed", ec="#d97706", lw=1.2))
    ax.text(x, y, text, ha="center", va="center", fontsize=8.5)

def arrow(x1, y1, x2, y2, label=None, lx=0.15, ly=0.12):
    ax.annotate("", (x2, y2), (x1, y1), arrowprops=dict(arrowstyle="->", lw=1.1, color="#374151"))
    if label:
        ax.text((x1+x2)/2 + lx, (y1+y2)/2 + ly, label, fontsize=8, color="#374151")

box(3, 12, 5.2, 1.0, "Start: i = 0, line = 1, stack = [ ]")
arrow(3, 11.5, 3, 10.95)
diamond(3, 10.1, 4.2, 1.6, "i < n ?")
arrow(3, 9.3, 3, 8.4, "yes")
box(3, 7.9, 4.6, 0.9, "ch = text[i]  (what is it?)")

# end-of-input checks
arrow(5.1, 10.1, 8.2, 10.1, "no", ly=0.15)
diamond(10.3, 10.1, 4.2, 1.6, "stack empty?")
arrow(12.4, 10.1, 15.0, 11.2, "yes", lx=-0.2, ly=0.2)
box(17.2, 11.2, 4.4, 1.0, "VALID", GOOD)
arrow(12.4, 10.1, 15.0, 9.0, "no", lx=-0.3, ly=-0.5)
box(17.6, 9.0, 5.6, 1.1, "UNCLOSED_OPENER\n(innermost opener, with its line/col)", ERR)

# dispatch bus
bus_y, top_y = 6.7, 6.0
xs = [2.4, 7.1, 11.8, 16.5, 21.2]
ax.plot([3, 3], [7.45, bus_y], color="#374151", lw=1.1)
ax.plot([xs[0], xs[-1]], [bus_y, bus_y], color="#374151", lw=1.1)
for x in xs:
    arrow(x, bus_y, x, top_y + 0.05)
box(xs[0], 5.3, 4.3, 1.3, "opener  ( [ {\npush (ch, i, line, col)\ni += 1")
box(xs[1], 5.3, 4.3, 1.3, "closer  ) ] }\ncheck the stack (below)")
box(xs[2], 5.3, 4.3, 1.3, "newline\nline += 1;  i += 1")
box(xs[3], 5.3, 4.3, 1.3, "any other char\ni += 1")
box(xs[4], 5.3, 4.3, 1.3, "quote  ' or \"\nskip the string,\nhonouring \\ escapes")

box(xs[1], 3.2, 4.3, 1.0, "stack empty?  yes -> error\nUNEXPECTED_CLOSER at i", ERR)
arrow(xs[1], 4.6, xs[1], 3.75)
box(xs[1], 1.6, 4.3, 1.0, "pop; type differs?  yes -> error\nMISMATCH at i (+ opener position)", ERR)
arrow(xs[1], 2.7, xs[1], 2.15, "no")
box(xs[4], 3.2, 4.3, 1.0, "no closing quote found\nUNTERMINATED_STRING", ERR)
arrow(xs[4], 4.6, xs[4], 3.75, "never closed")

ax.text(0.3, 0.55, "Cases without an error return to the test  i < n ?    |    each character is visited once and every push/pop is O(1)"
        "   =>   O(n) time, O(d) extra space (d = peak nesting depth)", fontsize=8.5, style="italic")
ax.set_title("Flowchart of the context-aware parser (parse_validate)", fontsize=11)
fig.tight_layout()
fig.savefig(os.path.join(os.path.dirname(os.path.abspath(__file__)), "results", "fig_flowchart.png"), dpi=170)
