"""Ve do thi SVG tu results/benchmark.csv (khong can thu vien ngoai).

Cach dung: python scripts/plot.py results/benchmark.csv results/plots

Tao:
  baseline_share.svg                : ti le bit load / store / compute / packet
  axons.svg, neurons.svg, bits.svg  : bit load / store / compute theo tham so
  sram.svg                          : bit doc SRAM theo dung luong SRAM,
                                      row_scan = all va used
  strategy_mem.svg, strategy_ops.svg, strategy_cycles.svg:
                                      luu luong SRAM, so phep toan, chu ky
Moi file SVG mo bang trinh duyet; re chuot len diem/cot de xem so lieu.
"""
import csv
import math
import os
import sys
from html import escape

# Bang mau phan loai (thu tu co dinh) va mau chu/luoi.
SERIES = ["#257de0", "#f47230", "#00b894"]
TEXT, TEXT2, GRID, AXIS, SURFACE = "#191919", "#666666", "#e6e6e6", "#b3b3b3", "#ffffff"
FONT = "font-family='system-ui, -apple-system, Segoe UI, sans-serif'"

W, H = 720, 440
ML, MR, MT, MB = 80, 150, 84, 56  # le: trai, phai (nhan cuoi duong), tren, duoi


def nice_max(v):
    if v <= 0:
        return 1
    p = 10 ** (len(str(int(v))) - 1)
    for m in (1, 1.2, 1.6, 2, 2.4, 3, 4, 5, 6, 8, 10):
        if m * p >= v:
            return m * p
    return 10 * p


def fmt(v):
    for div, suf in ((1e9, "G"), (1e6, "M"), (1e3, "k")):
        if abs(v) >= div:
            s = "%.1f" % (v / div)
            return (s[:-2] if s.endswith(".0") else s).replace(".", ",") + suf
    return ("%g" % v).replace(".", ",")


def svg_open(title, subtitle):
    return [
        "<svg xmlns='http://www.w3.org/2000/svg' width='%d' height='%d' "
        "viewBox='0 0 %d %d' role='img'>" % (W, H, W, H),
        "<title>%s</title>" % escape(title),
        "<rect width='100%%' height='100%%' fill='%s'/>" % SURFACE,
        "<text x='%d' y='26' %s font-size='16' font-weight='600' fill='%s'>%s</text>"
        % (ML, FONT, TEXT, escape(title)),
        "<text x='%d' y='46' %s font-size='12' fill='%s'>%s</text>"
        % (ML, FONT, TEXT2, escape(subtitle)),
    ]


def y_axis(out, ymax, ylabel, x0, x1, y0, y1):
    for i in range(5):
        v = ymax * i / 4
        y = y0 - (y0 - y1) * i / 4
        out.append("<line x1='%d' x2='%d' y1='%.1f' y2='%.1f' stroke='%s' stroke-width='1'/>"
                   % (x0, x1, y, y, GRID if i else AXIS))
        out.append("<text x='%d' y='%.1f' %s font-size='11' fill='%s' text-anchor='end'>%s</text>"
                   % (x0 - 8, y + 4, FONT, TEXT2, fmt(v)))
    out.append("<text x='16' y='%.1f' %s font-size='11' fill='%s' "
               "transform='rotate(-90 16 %.1f)' text-anchor='middle'>%s</text>"
               % ((y0 + y1) / 2, FONT, TEXT2, (y0 + y1) / 2, escape(ylabel)))


def log_axis(out, lo, hi, ylabel, x0, x1, y0, y1):
    """Truc y log10 tu 10^lo den 10^hi, moi vach mot luy thua cua 10."""
    for e in range(lo, hi + 1):
        y = y0 - (y0 - y1) * (e - lo) / (hi - lo)
        out.append("<line x1='%d' x2='%d' y1='%.1f' y2='%.1f' stroke='%s' stroke-width='1'/>"
                   % (x0, x1, y, y, GRID if e > lo else AXIS))
        out.append("<text x='%d' y='%.1f' %s font-size='11' fill='%s' text-anchor='end'>%s</text>"
                   % (x0 - 8, y + 4, FONT, TEXT2, fmt(10 ** e)))
    out.append("<text x='16' y='%.1f' %s font-size='11' fill='%s' "
               "transform='rotate(-90 16 %.1f)' text-anchor='middle'>%s</text>"
               % ((y0 + y1) / 2, FONT, TEXT2, (y0 + y1) / 2, escape(ylabel)))


def line_chart(path, title, subtitle, xlabel, ylabel, xs, series, unit="bit",
               logy=False):
    """series: [(ten, [gia tri...])], x cach deu (gia tri x la nhan).
    logy: truc y log10 (moi gia tri phai > 0)."""
    x0, x1, y0, y1 = ML, W - MR, H - MB, MT + 10
    ymax = nice_max(max(max(v) for _, v in series))
    out = svg_open(title, subtitle)
    if logy:
        lo = math.floor(math.log10(min(min(v) for _, v in series)))
        hi = max(lo + 1, math.ceil(math.log10(max(max(v) for _, v in series))))
        log_axis(out, lo, hi, ylabel, x0, x1, y0, y1)

        def ypos(v):
            return y0 - (y0 - y1) * (math.log10(v) - lo) / (hi - lo)
    else:
        y_axis(out, ymax, ylabel, x0, x1, y0, y1)

        def ypos(v):
            return y0 - (y0 - y1) * v / ymax
    # x so duong -> dat theo log2 (4, 8, 16, 64 KB cach dung ti le)
    try:
        lx = [math.log2(float(str(x).rstrip("KB"))) for x in xs]
    except ValueError:
        lx = list(range(len(xs)))
    span = (lx[-1] - lx[0]) or 1
    px = [x0 + (x1 - x0) * (v - lx[0]) / span for v in lx]
    for i, x in enumerate(xs):
        out.append("<text x='%.1f' y='%d' %s font-size='11' fill='%s' text-anchor='middle'>%s</text>"
                   % (px[i], y0 + 18, FONT, TEXT2, escape(str(x).replace(".", ","))))
    out.append("<text x='%.1f' y='%d' %s font-size='11' fill='%s' text-anchor='middle'>%s</text>"
               % ((x0 + x1) / 2, H - 12, FONT, TEXT2, escape(xlabel)))
    # legend (>= 2 series): mot hang rieng duoi tieu de phu
    lx = ML
    for k, (name, _) in enumerate(series):
        out.append("<rect x='%d' y='%d' width='14' height='3' rx='1.5' fill='%s'/>"
                   % (lx, 63, SERIES[k]))
        out.append("<text x='%d' y='%d' %s font-size='12' fill='%s'>%s</text>"
                   % (lx + 19, 68, FONT, TEXT, escape(name)))
        lx += 19 + 7 * len(name) + 24
    ends = []
    for k, (name, vals) in enumerate(series):
        pts = [(px[i], ypos(v)) for i, v in enumerate(vals)]
        out.append("<polyline fill='none' stroke='%s' stroke-width='2' "
                   "stroke-linejoin='round' stroke-linecap='round' points='%s'/>"
                   % (SERIES[k], " ".join("%.1f,%.1f" % p for p in pts)))
        for i, (x, y) in enumerate(pts):
            out.append("<circle cx='%.1f' cy='%.1f' r='4' fill='%s' stroke='%s' stroke-width='2'>"
                       "<title>%s, %s = %s: %s %s</title></circle>"
                       % (x, y, SERIES[k], SURFACE, escape(name), escape(xlabel),
                          xs[i], "{:,}".format(round(vals[i], 2)), escape(unit)))
        ends.append([pts[-1][1], name, vals[-1]])
    # nhan cuoi duong, day ra neu chong nhau
    ends.sort()
    for i in range(1, len(ends)):
        if ends[i][0] - ends[i - 1][0] < 28:
            ends[i][0] = ends[i - 1][0] + 28
    for y, name, v in ends:
        out.append("<text x='%d' y='%.1f' %s font-size='12' fill='%s'>"
                   "<tspan font-weight='600'>%s</tspan> %s</text>"
                   % (x1 + 10, y + 4, FONT, TEXT, escape(name), fmt(v)))
    out.append("</svg>")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out) + "\n")


def bar_chart(path, title, subtitle, unit, labels, vals, show=fmt):
    """Thanh ngang, 1 chuoi (khong can legend), nhan gia tri o cuoi thanh."""
    x0, x1 = 260, W - 80
    top = MT + 10
    bh = min(64, (H - top - 30) / len(labels) - 8)
    vmax = nice_max(max(vals))
    out = svg_open(title, subtitle)
    for i in range(5):
        x = x0 + (x1 - x0) * i / 4
        out.append("<line x1='%.1f' x2='%.1f' y1='%d' y2='%d' stroke='%s'/>"
                   % (x, x, top, H - 30, GRID if i else AXIS))
        out.append("<text x='%.1f' y='%d' %s font-size='11' fill='%s' text-anchor='middle'>%s</text>"
                   % (x, H - 14, FONT, TEXT2, show(vmax * i / 4)))
    for i, (lab, v) in enumerate(zip(labels, vals)):
        y = top + 6 + i * (bh + 8)
        w = max(1.0, (x1 - x0) * v / vmax)
        out.append("<text x='%d' y='%.1f' %s font-size='12' fill='%s' text-anchor='end'>%s</text>"
                   % (x0 - 8, y + bh / 2 + 4, FONT, TEXT, escape(lab)))
        out.append("<path d='M%.1f,%.1f h%.1f a4,4 0 0 1 4,4 v%.1f a4,4 0 0 1 -4,4 h-%.1f z' "
                   "fill='%s'><title>%s: %s %s</title></path>"
                   % (x0, y, w - 4, bh - 8, w - 4, SERIES[0], escape(lab),
                      "{:,}".format(round(v, 1)), escape(unit)))
        out.append("<text x='%.1f' y='%.1f' %s font-size='11' fill='%s'>%s</text>"
                   % (x0 + w + 6, y + bh / 2 + 4, FONT, TEXT2, show(v)))
    out.append("</svg>")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out) + "\n")


def pct(v):
    return ("%.1f%%" % v).replace(".", ",")


def scatter_chart(path, title, subtitle, xlabel, ylabel, pts, front, marks):
    """Do thi phan tan, hai truc log10.
    pts: [(x, y, mo ta)]; front: cac diem Pareto, noi bang duong;
    marks: [(x, y, nhan, mo ta)] diem can chi ro."""
    x0, x1, y0, y1 = ML, W - 40, H - MB, MT + 10
    lim = [(math.log10(min(p[k] for p in pts)) - 0.08,
            math.log10(max(p[k] for p in pts)) + 0.08) for k in (0, 1)]
    out = svg_open(title, subtitle)

    def xy(p):
        fx, fy = ((math.log10(p[k]) - lim[k][0]) / (lim[k][1] - lim[k][0])
                  for k in (0, 1))
        return x0 + (x1 - x0) * fx, y0 - (y0 - y1) * fy

    def ticks(k):
        lo, hi = lim[k]
        return [m * 10.0 ** e for e in range(math.floor(lo), math.ceil(hi) + 1)
                for m in (1, 2, 5) if lo <= math.log10(m * 10.0 ** e) <= hi]

    for v in ticks(1):
        y = xy((pts[0][0], v))[1]
        out.append("<line x1='%d' x2='%d' y1='%.1f' y2='%.1f' stroke='%s'/>"
                   % (x0, x1, y, y, GRID))
        out.append("<text x='%d' y='%.1f' %s font-size='11' fill='%s' text-anchor='end'>%s</text>"
                   % (x0 - 8, y + 4, FONT, TEXT2, fmt(v)))
    out.append("<line x1='%d' x2='%d' y1='%d' y2='%d' stroke='%s'/>"
               % (x0, x1, y0, y0, AXIS))
    out.append("<text x='16' y='%.1f' %s font-size='11' fill='%s' "
               "transform='rotate(-90 16 %.1f)' text-anchor='middle'>%s</text>"
               % ((y0 + y1) / 2, FONT, TEXT2, (y0 + y1) / 2, escape(ylabel)))
    for v in ticks(0):
        out.append("<text x='%.1f' y='%d' %s font-size='11' fill='%s' "
                   "text-anchor='middle'>%s</text>"
                   % (xy((v, pts[0][1]))[0], y0 + 18, FONT, TEXT2, fmt(v)))
    out.append("<text x='%.1f' y='%d' %s font-size='11' fill='%s' text-anchor='middle'>%s</text>"
               % ((x0 + x1) / 2, H - 12, FONT, TEXT2, escape(xlabel)))
    lx = ML
    for color, name in ((AXIS, "mọi cấu hình"), (SERIES[0], "đường Pareto"),
                        (SERIES[1], "cấu hình được chỉ rõ")):
        out.append("<circle cx='%d' cy='64' r='4' fill='%s'/>" % (lx + 4, color))
        out.append("<text x='%d' y='68' %s font-size='12' fill='%s'>%s</text>"
                   % (lx + 14, FONT, TEXT, escape(name)))
        lx += 14 + 7 * len(name) + 24

    def dot(p, r, color, tip):
        out.append("<circle cx='%.1f' cy='%.1f' r='%d' fill='%s' stroke='%s' "
                   "stroke-width='1.5'><title>%s</title></circle>"
                   % (xy(p) + (r, color, SURFACE, escape(tip))))

    for p in pts:
        dot(p, 4, AXIS, p[2])
    out.append("<polyline fill='none' stroke='%s' stroke-width='2' points='%s'/>"
               % (SERIES[0], " ".join("%.1f,%.1f" % xy(p) for p in front)))
    for p in front:
        dot(p, 5, SERIES[0], p[2])
    for x, y, lab, tip in marks:
        px, py = xy((x, y))
        dot((x, y), 7, SERIES[1], tip)
        end = px > (x0 + x1) / 2
        out.append("<text x='%.1f' y='%.1f' %s font-size='12' font-weight='600' "
                   "fill='%s' stroke='#ffffff' stroke-width='4' paint-order='stroke' "
                   "text-anchor='%s'>%s</text>"
                   % (px + (-10 if end else 0), py - 14, FONT, TEXT,
                      "end" if end else "start", escape(lab)))
    out.append("</svg>")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out) + "\n")


def main():
    src, dst = sys.argv[1], sys.argv[2]
    os.makedirs(dst, exist_ok=True)
    rows = list(csv.DictReader(open(src, newline="")))
    by = {}
    for r in rows:
        grp, val = r["label"].split(":", 1)
        by.setdefault(grp, []).append((val, r))
    trained = "model MNIST đã huấn luyện, 100 ảnh"
    rand = "model ngẫu nhiên, 20 tick"

    def lsc(grp, xlabel, title, note):
        if grp not in by:
            return
        xs = [v for v, _ in by[grp]]
        series = [(g, [int(r[g + "_bits"]) for _, r in by[grp]])
                  for g in ("load", "store", "compute")]
        line_chart(os.path.join(dst, grp + ".svg"), title, note, xlabel,
                   "số bit (tổng cả lần chạy)", xs, series)

    lsc("axons", "số axon mỗi core (A)", "Load / store / compute theo số axon",
        "N = 256; %s; load và store gần trùng nhau" % rand)
    lsc("neurons", "số neuron mỗi core (N)", "Load / store / compute theo số neuron",
        "A = 256; %s; load và store gần trùng nhau" % rand)
    lsc("bits", "độ rộng trường số (bit)", "Load / store / compute theo độ rộng bit",
        "A = N = 256; %s; load và store gần trùng nhau" % trained)

    if "baseline" in by:
        r = by["baseline"][0][1]
        v = [int(r[g + "_bits"]) for g in ("load", "store", "compute", "comm")]
        bar_chart(os.path.join(dst, "baseline_share.svg"),
                  "Cấu hình gốc: tỉ lệ số bit theo nhóm",
                  "cấu hình gốc; %s" % trained, "%",
                  ["load (đọc)", "store (ghi)", "compute (tính)", "truyền packet"],
                  [100.0 * x / sum(v) for x in v], pct)

    if "sram" in by:
        caps, alls, useds = [], [], []
        for v, r in by["sram"]:
            kb, scan = v.split("-")
            if scan == "all":
                caps.append(kb)
                alls.append(int(r["SRAM_READ_bits"]))
            else:
                useds.append(int(r["SRAM_READ_bits"]))
        line_chart(os.path.join(dst, "sram.svg"),
                   "Quét cả SRAM thì SRAM càng lớn càng tốn",
                   "N = số dòng vừa SRAM; %s; 4 và 8 KB không nạp được model" % trained,
                   "dung lượng SRAM mỗi core", "bit đọc SRAM",
                   caps, [("quét mọi dòng", alls), ("chỉ dòng có neuron", useds)])

    if "strategy" in by:
        name = {"all": "mọi dòng", "used": "dòng có neuron",
                "full_row": "ghi cả dòng", "potential": "ghi điện thế"}
        keep = [(v, r) for v, r in by["strategy"] if v.endswith("skip0")]
        labs = [" + ".join(name[x] for x in v.split("-")[:2]) for v, _ in keep]
        note = "đọc + ghi; output không đổi; %s" % trained
        bar_chart(os.path.join(dst, "strategy_mem.svg"),
                  "Lưu lượng SRAM theo chiến lược", note, "bit", labs,
                  [int(r["SRAM_READ_bits"]) + int(r["SRAM_WRITE_bits"]) for _, r in keep])
        bar_chart(os.path.join(dst, "strategy_ops.svg"),
                  "Số phép toán theo chiến lược (AND + cộng)",
                  "output không đổi; %s" % trained, "phép", labs,
                  [int(r["compute_count"]) for _, r in keep])
        bar_chart(os.path.join(dst, "strategy_cycles.svg"),
                  "Chu kỳ mô phỏng theo chiến lược",
                  "1 compute unit; %s" % trained, "chu kỳ", labs,
                  [int(r["sim_cycles"]) for _, r in keep])
    print("do thi -> %s" % dst)


if __name__ == "__main__":
    main()
