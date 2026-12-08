#!/usr/bin/env python3
"""The map as places, and what the bots did with it, in a simulated match.

    python port/tools/botsim/places.py <game.log> [<game.log> ...]

Reads the "botsim" lines written by port/sdk/online/mp_bots_places.inl and mp_bots_picture.inl:
  PL            the places the map was gathered into (size, ways out, how open, how many others each sees)
  E ev=goto     a bot choosing where to go by its picture of the match (a = place x 10 + hold)
  E ev=keep     a bot carrying on to the place it had already chosen, after losing the waypoint it was walking to
  S2 ... pl= thr=   once a second: the place the bot is in, and how much enemy it reckons can see into it

For each bot: who it is (ev=char), whether the new knowledge was on (in a run with --ab 2097152 the odd-numbered
bots have it off), kills and deaths, how much of its time it spent in its favourite place and its favourite three
(a bot that owns some ground scores high, a wanderer low), how many different places it passed through, how much of
its time it was holding, and how far off it fought.
"""
import collections
import re
import statistics
import sys

KINDS = ["rusher", "slayer", "anchor", "support", "tactician", "marksman", "runner"]
EV = re.compile(r"botsim E t=(-?\d+) p=(\d+) ev=(\w+) a=(-?\d+) b=(-?\d+)")
ST = re.compile(r"botsim S t=(-?\d+) p=(\d+) .*? m=(\w+) .*? ed=(-?\d+)")
S2 = re.compile(r"botsim S2 t=(-?\d+) p=(\d+) .*? hold=(\d+) .*? pl=(-?\d+) thr=(-?\d+)")
PL = re.compile(r"botsim PL i=(\d+) x=(-?\d+) y=(-?\d+) z=(-?\d+) n=(\d+) r=(\d+) v=(-?\d+) open=(\d+) sees=(\d+)(?: some=\d+)? to=([\d,]*)")
START = re.compile(r"botsim M t=(-?\d+) ev=start .*?ab=(\d+)")


def lean(v):
    return v / 49.5 - 1.0


def read(path):
    places = {}
    bots = collections.defaultdict(lambda: dict(place=collections.Counter(), thr=[], hold=0, secs=0, gotos=0, keeps=0, holds=0,
                                                kills=0, deaths=0, ed=[], modes=collections.Counter()))
    ab = 0
    for line in open(path, errors="replace"):
        m = EV.search(line)
        if m:
            p, ev, a, b = int(m.group(2)), m.group(3), int(m.group(4)), int(m.group(5))
            bot = bots[p]
            if ev == "char":
                bot["kind"] = a // 1000
                bot["bold"] = (a % 1000) / 100.0 - 1.0
                bot["reach"] = lean(b // 10000 % 100)
                bot["patient"] = lean(b // 100 % 100)
            elif ev == "goto":
                bot["gotos"] += 1
                bot["holds"] += a % 10
            elif ev == "keep":
                bot["keeps"] += 1
            elif ev == "death":
                bot["deaths"] += 1
                if 0 <= a < 16:
                    bots[a]["kills"] += 1
            continue
        m = S2.search(line)
        if m:
            p, hold, pl, thr = int(m.group(2)), int(m.group(3)), int(m.group(4)), int(m.group(5))
            bot = bots[p]
            bot["secs"] += 1
            bot["hold"] += hold
            if pl >= 0:
                bot["place"][pl] += 1
                bot["thr"].append(thr / 100.0)
            continue
        m = ST.search(line)
        if m:
            p, ed = int(m.group(2)), int(m.group(4))
            bots[p]["modes"][m.group(3)] += 1
            if ed > 0 and m.group(3) == "engage":
                bots[p]["ed"].append(ed / 100.0)
            continue
        m = PL.search(line)
        if m:
            places[int(m.group(1))] = dict(n=int(m.group(5)), r=int(m.group(6)) / 100.0, open=int(m.group(8)) / 100.0,
                                           sees=int(m.group(9)), links=len([x for x in m.group(10).split(",") if x]))
            continue
        m = START.search(line)
        if m:
            ab = int(m.group(2))
    return places, bots, ab


def rank_corr(xs, ys):
    if len(xs) < 4:
        return float("nan")

    def ranks(v):
        order = sorted(range(len(v)), key=lambda i: v[i])
        r = [0.0] * len(v)
        for k, i in enumerate(order):
            r[i] = k
        return r
    rx, ry = ranks(xs), ranks(ys)
    mx, my = statistics.mean(rx), statistics.mean(ry)
    num = sum((a - mx) * (b - my) for a, b in zip(rx, ry))
    den = (sum((a - mx) ** 2 for a in rx) * sum((b - my) ** 2 for b in ry)) ** 0.5
    return num / den if den else float("nan")


def report(path):
    places, bots, ab = read(path)
    print("==", path)
    if not places:
        print("  no places in this log (the map's places were never made, or the build is older)")
        return
    sizes = [p["n"] for p in places.values()]
    print("  places: %d, waypoints in each %d / %d / %d (least, middle, most), ways out %.1f on average, "
          "sees %.0f others on average, open %.0f%% on average" % (
              len(places), min(sizes), statistics.median(sizes), max(sizes),
              statistics.mean(p["links"] for p in places.values()), statistics.mean(p["sees"] for p in places.values()),
              100 * statistics.mean(p["open"] for p in places.values())))
    off = (ab & 2097152) != 0
    print("  bot kind       new  kills deaths  chose kept held%  top-place% top3%  places  holding%  threat  fights-at  bold patient reach")
    rows = []
    for p in sorted(bots):
        b = bots[p]
        if b["secs"] < 20:
            continue
        on = not (off and (p & 1))
        total = sum(b["place"].values()) or 1
        top = b["place"].most_common(3)
        top1 = 100.0 * top[0][1] / total if top else 0.0
        top3 = 100.0 * sum(c for _, c in top) / total
        thr = statistics.mean(b["thr"]) if b["thr"] else float("nan")
        ed = statistics.median(b["ed"]) if b["ed"] else float("nan")
        kind = KINDS[b["kind"]] if "kind" in b and 0 <= b["kind"] < len(KINDS) else "-"
        rows.append((p, on, b, top1, top3, thr, ed))
        print("  %2d  %-9s  %-3s  %4d  %4d   %4d %4d  %3.0f    %5.1f     %5.1f   %4d    %5.1f    %5.2f   %6.1f    %+.2f %+.2f  %+.2f" % (
            p, kind, "yes" if on else "no", b["kills"], b["deaths"], b["gotos"], b["keeps"],
            100.0 * b["holds"] / b["gotos"] if b["gotos"] else 0.0, top1, top3, len(b["place"]),
            100.0 * b["hold"] / b["secs"], thr, ed, b.get("bold", 0.0), b.get("patient", 0.0), b.get("reach", 0.0)))
    for label, want in (("with the new knowledge", True), ("without", False)):
        sel = [r for r in rows if r[1] == want]
        if not sel:
            continue
        k, d = sum(r[2]["kills"] for r in sel), sum(r[2]["deaths"] for r in sel)
        print("  %-24s %d bots: %d kills, %d deaths, top place %.0f%%, holding %.0f%%, threat where they stood %.2f" % (
            label, len(sel), k, d, statistics.mean(r[3] for r in sel),
            statistics.mean(100.0 * r[2]["hold"] / r[2]["secs"] for r in sel),
            statistics.mean(r[5] for r in sel if r[5] == r[5]) if any(r[5] == r[5] for r in sel) else float("nan")))
    sel = [r for r in rows if r[1] and "patient" in r[2]]
    if len(sel) >= 4:
        print("  among those with it on (rank correlation, -1..1): patient with keeping to one place %+.2f, "
              "patient with holding %+.2f, bold with threat where it stood %+.2f, reach with fight distance %+.2f" % (
                  rank_corr([r[2]["patient"] for r in sel], [r[3] for r in sel]),
                  rank_corr([r[2]["patient"] for r in sel], [r[2]["hold"] / r[2]["secs"] for r in sel]),
                  rank_corr([r[2]["bold"] for r in sel if r[5] == r[5]], [r[5] for r in sel if r[5] == r[5]]),
                  rank_corr([r[2]["reach"] for r in sel if r[6] == r[6]], [r[6] for r in sel if r[6] == r[6]])))


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 1
    for path in sys.argv[1:]:
        report(path)
    return 0


if __name__ == "__main__":
    sys.exit(main())
