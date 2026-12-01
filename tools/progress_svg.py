#!/usr/bin/env python3
"""Draw the progress pictures for the README from the objdiff report.

    tools/progress_svg.py [build/report.json] [OUTDIR] [--history PREV.json] [--sha SHA] [--date ISO]

Writes into OUTDIR (default build/progress):
- progress.svg: the headline numbers, one bar that splits the code into matched C, C drafts
  that do not match yet (NONMATCH) and code nobody has started, and a map of all code units
  (area = size of the code) in which every unit is split the same way;
- history.svg and history.json: the share of matched code over time. history.json holds one
  entry per measured commit: the entries of tools/progress_history.json (measured afterwards
  for the commits before the pictures kept a history), those of PREV.json (the history.json
  of the last run) and the current report for SHA at DATE (both default to the checked-out
  commit);
- badge-code.svg, badge-functions.svg, badge-complete.svg: shields-style badges.

The Gitea workflow (.gitea/workflows/progress.yml) runs this after every push and publishes the
files on the `progress` branch. The SVGs follow the viewer's light or dark color scheme.
"""
import argparse
import datetime
import json
import os
import subprocess
from xml.sax.saxutils import escape

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SEED = os.path.join(ROOT, "tools/progress_history.json")
W = 950
PAD = 24
FONT = 'system-ui,-apple-system,"Segoe UI",Helvetica,Arial,sans-serif'
STATES = [("matched", "Matched"), ("draft", "Draft (NONMATCH)"), ("none", "Not started")]
KEEP = ["matched_code", "total_code", "matched_code_percent", "fuzzy_match_percent", "matched_functions",
        "total_functions", "complete_code_percent", "complete_units", "total_units"]

# Colors by role, light and dark (the dark steps are their own, checked against the dark surface).
# matched/draft are the green and blue of a palette whose pair passes the color-vision checks in
# both modes; "not started" is a neutral gray one step off the surface.
STYLE = """<style>
svg{--surface:#ffffff;--ink:#191919;--ink2:#666666;--grid:#e7e7e7;--axis:#c2c2c2;
--matched:#2ea043;--draft:#257de0;--none:#d4d4d4}
@media (prefers-color-scheme:dark){svg{--surface:#191919;--ink:#efefef;--ink2:#9c9c9c;--grid:#303030;
--axis:#474747;--matched:#238636;--draft:#338ced;--none:#3b3b3b}}
.bg{fill:var(--surface)}.ink{fill:var(--ink)}.ink2{fill:var(--ink2)}
.matched{fill:var(--matched)}.draft{fill:var(--draft)}.none{fill:var(--none)}
.grid{stroke:var(--grid);stroke-width:1}.axis{stroke:var(--axis);stroke-width:1}
.l-matched{stroke:var(--matched)}.l-draft{stroke:var(--draft)}
.line{fill:none;stroke-width:2;stroke-linejoin:round;stroke-linecap:round}
.ring{stroke:var(--surface);stroke-width:2}
text{font-family:%s}.num{font-variant-numeric:tabular-nums}
</style>""" % FONT


def num(m, k):
    return float(m.get(k, 0) or 0)


def text_width(s, size):
    """Approximate width of s in the sans at size px (for layout only)."""
    w = 0.0
    for c in s:
        if c.isdigit():
            w += 0.56
        elif c in ".,:;il|!' ":
            w += 0.28
        elif c in "%":
            w += 0.85
        elif c in "/()-":
            w += 0.33
        elif c in "mwMW":
            w += 0.85
        elif c.isupper():
            w += 0.62
        else:
            w += 0.53
    return w * size


def text(x, y, s, size, cls="ink", weight=400, anchor="start", extra=""):
    return (f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" font-weight="{weight}" class="{cls}" '
            f'text-anchor="{anchor}"{extra}>{escape(s)}</text>')


def svg(w, h, label, body):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" '
            f'role="img" aria-label="{escape(label)}"><title>{escape(label)}</title>{STYLE}'
            f'<rect class="bg" width="{w}" height="{h}" rx="6"/>' + "\n".join(body) + "</svg>\n")


def state_bytes(units):
    """Bytes and function counts per state: matched (100 %), draft (some C, not 100 %), none."""
    b = {k: 0 for k, _ in STATES}
    n = {k: 0 for k, _ in STATES}
    for u in units:
        for f in u.get("functions", []):
            p = f.get("fuzzy_match_percent", 0) or 0
            k = "matched" if p >= 100 else "draft" if p > 0 else "none"
            b[k] += int(f.get("size", 0))
            n[k] += 1
    return b, n


def worst(row, length):
    s = sum(row)
    return max(length * length * max(row) / (s * s), (s * s) / (length * length * min(row)))


def squarify(items, x, y, w, h):
    """Squarified treemap (Bruls, Huizing, van Wijk): items are (area, data) sorted by area,
    largest first, with the areas adding up to w * h."""
    out = []
    while items:
        length = min(w, h)
        row = [items.pop(0)]
        while items and worst([a for a, _ in row + items[:1]], length) <= worst([a for a, _ in row], length):
            row.append(items.pop(0))
        s = sum(a for a, _ in row)
        if w >= h:
            rw = s / h if h else 0
            yy = y
            for a, d in row:
                rh = a / rw if rw else 0
                out.append((x, yy, rw, rh, d))
                yy += rh
            x, w = x + rw, w - rw
        else:
            rh = s / w if w else 0
            xx = x
            for a, d in row:
                rw = a / rh if rh else 0
                out.append((xx, y, rw, rh, d))
                xx += rw
            y, h = y + rh, h - rh
    return out


def split(x, y, w, h, parts, gap):
    """Cut a rectangle along its longer side into parts (fractions adding up to 1), with gap
    between neighbours. Yields (x, y, w, h, index) for the parts that are not empty."""
    horizontal = w >= h
    length = w if horizontal else h
    shown = [i for i, p in enumerate(parts) if p > 0]
    avail = length - gap * (len(shown) - 1)
    pos = 0.0
    for i in shown:
        size = avail * parts[i]
        if horizontal:
            yield x + pos, y, size, h, i
        else:
            yield x, y + pos, w, size, i
        pos += size + gap


def rect(x, y, w, h, cls, rx=0):
    r = f' rx="{rx}"' if rx else ""
    return f'<rect x="{x:.2f}" y="{y:.2f}" width="{max(w, 0):.2f}" height="{max(h, 0):.2f}" class="{cls}"{r}/>'


def stamp(sha, date):
    d = date[:10] if date else ""
    return " ".join(p for p in (f"at {sha[:7]}" if sha else "", f"on {d}" if d else "") if p)


def progress(report, sha, date):
    m = report["measures"]
    units = [u for u in report["units"] if num(u.get("measures", {}), "total_code") > 0]
    total = sum(num(u["measures"], "total_code") for u in units)
    b, n = state_bytes(units)
    code = num(m, "matched_code_percent")
    body = []

    # headline: the share of matched code, then three numbers
    body.append(text(PAD, 54, f"{code:.2f}%", 40, weight=600))
    body.append(text(PAD, 76, "of the code matches the original", 13, "ink2"))
    tiles = [(f"{m['matched_functions']} / {m['total_functions']}", "functions matched"),
             (f"{num(m, 'fuzzy_match_percent'):.2f}%", "fuzzy match (drafts count in part)"),
             (f"{m.get('complete_units', 0)} / {m.get('total_units', 0)}", "units complete")]
    x = 300
    for value, label in tiles:
        body.append(text(x, 46, value, 22, weight=600))
        body.append(text(x, 66, label, 12, "ink2"))
        x += max(text_width(value, 22), text_width(label, 12)) + 48

    # one bar: the code split by state, with the legend below it
    by, bh, bw = 96, 14, W - 2 * PAD
    body.append(f'<clipPath id="bar"><rect x="{PAD}" y="{by}" width="{bw}" height="{bh}" rx="4"/></clipPath>')
    seg = [rect(sx, sy, sw, sh, STATES[i][0]) for sx, sy, sw, sh, i in
           split(PAD, by, bw, bh, [b[k] / total for k, _ in STATES], 2)]
    body.append('<g clip-path="url(#bar)">' + "".join(seg) + "</g>")
    x = PAD
    for k, name in STATES:
        pct = b[k] / total * 100
        fn = "function" if n[k] == 1 else "functions"
        body.append(rect(x, 132, 10, 10, k, 2))
        body.append(text(x + 16, 141.5, name, 13))
        nx = x + 16 + text_width(name, 13) + 6
        detail = f"{pct:.1f}% · {n[k]} {fn}"
        body.append(text(nx, 141.5, detail, 13, "ink2"))
        x = nx + text_width(detail, 13) + 28

    # the map: every unit split the same way
    ty, th, tw = 160, 400, W - 2 * PAD
    items = sorted(((num(u["measures"], "total_code") * tw * th / total, u) for u in units), key=lambda t: -t[0])
    for x0, y0, w0, h0, u in squarify(items, PAD, ty, tw, th):
        ub, un = state_bytes([u])
        size = sum(ub.values()) or 1
        um = u["measures"]
        title = (f"{u['name']}: {num(um, 'matched_code_percent'):.1f}% matched, {un['matched']} of "
                 f"{sum(un.values())} functions" + (f", {un['draft']} drafts" if un["draft"] else ""))
        # a 2px gap of surface between units, 1px between the parts of a unit
        parts = [rect(sx, sy, sw, sh, STATES[i][0]) for sx, sy, sw, sh, i in
                 split(x0 + 1, y0 + 1, w0 - 2, h0 - 2, [ub[k] / size for k, _ in STATES], 1)]
        body.append(f"<g><title>{escape(title)}</title>{''.join(parts)}</g>")

    cats = " · ".join(f"{c.get('name', c['id']).lower()} {num(c['measures'], 'matched_code_percent'):.2f}%"
                      for c in report.get("categories", []))
    body.append(text(PAD, ty + th + 24, "Every block is a code unit, its area the size of its code. "
                     f"Measured with objdiff {stamp(sha, date)}.", 12, "ink2"))
    body.append(text(W - PAD, ty + th + 24, cats, 12, "ink2", anchor="end"))
    label = (f"Progress: {code:.2f}% of the code matched, {m['matched_functions']} of "
             f"{m['total_functions']} functions, fuzzy {num(m, 'fuzzy_match_percent'):.2f}%")
    return svg(W, ty + th + 40, label, body)


def parse_date(s):
    return datetime.datetime.fromisoformat(s.replace("Z", "+00:00"))


def history_svg(hist):
    H = 300
    x0, x1, y0, y1 = 64, W - 96, 92, H - 44
    body = [text(PAD, 32, "Progress over time", 16, weight=600),
            text(PAD, 52, "Share of the code that matches, measured after every push", 12, "ink2")]
    # legend (two series): a line swatch and the name
    lx = W - PAD
    for cls, name in reversed([("matched", "Matched code"), ("draft", "Fuzzy match")]):
        lx -= text_width(name, 12)
        body.append(text(lx, 52, name, 12))
        lx -= 24
        body.append(f'<line x1="{lx}" y1="48" x2="{lx + 16}" y2="48" class="line l-{cls}"/>')
        lx -= 20
    t = [parse_date(h["date"]) for h in hist]
    start = t[0] - datetime.timedelta(days=1)
    end = max(t[-1] + datetime.timedelta(days=1), start + datetime.timedelta(days=14))
    span = (end - start).total_seconds()

    def px(d):
        return x0 + (d - start).total_seconds() / span * (x1 - x0)

    def py(p):
        return y1 - p / 100 * (y1 - y0)

    for p in (0, 25, 50, 75, 100):
        body.append(f'<line x1="{x0}" y1="{py(p):.1f}" x2="{x1}" y2="{py(p):.1f}" '
                    f'class="{"axis" if p == 0 else "grid"}"/>')
        body.append(text(x0 - 8, py(p) + 4, f"{p}%", 11, "ink2 num", anchor="end"))
    # weekly ticks on Mondays (every second week when the history gets long)
    day = (start + datetime.timedelta(days=(7 - start.weekday()) % 7)).replace(hour=0, minute=0, second=0)
    step = 7 if (end - start).days <= 120 else 14 if (end - start).days <= 240 else 28
    while day <= end:
        if px(day) >= x0:
            body.append(f'<line x1="{px(day):.1f}" y1="{y1}" x2="{px(day):.1f}" y2="{y1 + 4}" class="axis"/>')
            body.append(text(px(day), y1 + 18, day.strftime("%b %-d"), 11, "ink2", anchor="middle"))
        day += datetime.timedelta(days=step)
    ends = []
    for key, cls in (("fuzzy_match_percent", "draft"), ("matched_code_percent", "matched")):
        pts = [(px(d), py(num(h, key))) for d, h in zip(t, hist)]
        body.append(f'<polyline class="line l-{cls}" points="{" ".join(f"{a:.1f},{b:.1f}" for a, b in pts)}"/>')
        for i, (a, b) in enumerate(pts):
            if len(pts) <= 40 or i == len(pts) - 1:
                body.append(f'<circle cx="{a:.1f}" cy="{b:.1f}" r="4" class="{cls} ring"/>')
        ends.append([pts[-1][1], f"{num(hist[-1], key):.2f}%", pts[-1][0]])
    # direct labels at the last points, kept apart by at least 14px
    ends.sort()
    if ends[1][0] - ends[0][0] < 14:
        mid = (ends[0][0] + ends[1][0]) / 2
        ends[0][0], ends[1][0] = mid - 7, mid + 7
    for y, s, x in ends:
        body.append(text(x + 10, y + 4, s, 12, "ink num", weight=600))
    last = hist[-1]
    label = (f"Progress over time: {num(last, 'matched_code_percent'):.2f}% of the code matched on "
             f"{last['date'][:10]}, {len(hist)} measurements since {hist[0]['date'][:10]}")
    return svg(W, H, label, body)


def merge_history(report, prev_path, sha, date):
    entries = {}
    for path in (SEED, prev_path):
        if path and os.path.exists(path):
            with open(path) as f:
                for e in json.load(f):
                    entries[e["sha"]] = e
    m = report["measures"]
    entries[sha] = {"sha": sha, "date": date, **{k: m.get(k) for k in KEEP}}
    return sorted(entries.values(), key=lambda e: parse_date(e["date"]))


# shields.io "flat" badge, Verdana 11px widths (approximate per character)
WIDTH = {**{c: 7.0 for c in "0123456789"}, ".": 3.6, "%": 11.9, "/": 4.9, " ": 3.5, "i": 2.8,
         "l": 2.8, "f": 3.9, "t": 4.3, "r": 4.7, "m": 10.6, "w": 9.0, "C": 7.6, "F": 6.3}


def badge_width(s):
    return sum(WIDTH.get(c, 7.5 if c.isupper() else 6.6) for c in s)


def badge(label, value, color="#007ec6"):
    lw, vw = round(badge_width(label)) + 10, round(badge_width(value)) + 10
    w = lw + vw

    def txt(x, s, width):
        return (f'<text aria-hidden="true" x="{x * 10}" y="150" fill="#010101" fill-opacity=".3" '
                f'transform="scale(.1)" textLength="{width * 10}">{escape(s)}</text>'
                f'<text x="{x * 10}" y="140" transform="scale(.1)" fill="#fff" '
                f'textLength="{width * 10}">{escape(s)}</text>')
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="20" role="img" '
            f'aria-label="{escape(label)}: {escape(value)}"><title>{escape(label)}: {escape(value)}</title>'
            '<linearGradient id="s" x2="0" y2="100%"><stop offset="0" stop-color="#bbb" stop-opacity=".1"/>'
            '<stop offset="1" stop-opacity=".1"/></linearGradient>'
            f'<clipPath id="r"><rect width="{w}" height="20" rx="3" fill="#fff"/></clipPath>'
            f'<g clip-path="url(#r)"><rect width="{lw}" height="20" fill="#555"/>'
            f'<rect x="{lw}" width="{vw}" height="20" fill="{color}"/>'
            f'<rect width="{w}" height="20" fill="url(#s)"/></g>'
            '<g fill="#fff" text-anchor="middle" font-family="Verdana,Geneva,DejaVu Sans,sans-serif" '
            'text-rendering="geometricPrecision" font-size="110">'
            f'{txt(lw / 2, label, lw - 10)}{txt(lw + vw / 2, value, vw - 10)}</g></svg>\n')


def git(*args):
    try:
        return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return ""


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("report", nargs="?", default=os.path.join(ROOT, "build/report.json"))
    ap.add_argument("outdir", nargs="?", default=os.path.join(ROOT, "build/progress"))
    ap.add_argument("--history", help="history.json of the last run")
    ap.add_argument("--sha", default=os.environ.get("GITHUB_SHA") or git("rev-parse", "HEAD"))
    ap.add_argument("--date", default=git("log", "-1", "--format=%cI"))
    a = ap.parse_args()
    date = a.date or datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds")
    with open(a.report) as f:
        report = json.load(f)
    m = report["measures"]
    hist = merge_history(report, a.history, a.sha, date)
    os.makedirs(a.outdir, exist_ok=True)
    files = {
        "progress.svg": progress(report, a.sha, date),
        "history.svg": history_svg(hist),
        "history.json": json.dumps(hist, indent=1) + "\n",
        "badge-code.svg": badge("Code", f"{num(m, 'matched_code_percent'):.2f}%"),
        "badge-functions.svg": badge("Functions", f"{m['matched_functions']}/{m['total_functions']}"),
        "badge-complete.svg": badge("Complete", f"{num(m, 'complete_code_percent'):.2f}%"),
    }
    for name, content in files.items():
        with open(os.path.join(a.outdir, name), "w") as f:
            f.write(content)
    print(f"wrote {', '.join(files)} to {a.outdir}: {num(m, 'matched_code_percent'):.2f}% matched, "
          f"{len(hist)} history entries")


if __name__ == "__main__":
    main()
