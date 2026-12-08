"""Who each bot was in a simulated match, and whether it showed in how it played.

    python port/tools/botsim/character.py <game.log> [<game.log> ...]

Reads the "botsim" lines the bot code writes (port/sdk/online/mp_bots_character.inl): each bot's kind and leanings
(ev=char, ev=char2), its changes of approach (ev=mood), and beside them what it did: kills and deaths, how far off it
fought, how its time was split, how often it broke off a fight early, went after someone, or held a position.
A character that does not show in these columns is not doing anything.
"""
import collections
import re
import statistics
import sys

KINDS = ["rusher", "slayer", "anchor", "support", "tactician", "marksman", "runner"]
STANCE = ["easing off", "as it comes", "leaning in"]
EV = re.compile(r"botsim E t=(-?\d+) p=(\d+) ev=(\w+) a=(-?\d+) b=(-?\d+)")
ST = re.compile(r"botsim S t=(-?\d+) p=(\d+) .*? m=(\w+) .*? ed=(-?\d+)")


def lean(v):
    return v / 49.5 - 1.0


def read(path):
    bots = collections.defaultdict(lambda: dict(ev=collections.Counter(), modes=collections.Counter(), ed=[], moods=[],
                                                kills=0, deaths=0))
    for line in open(path, errors="replace"):
        m = EV.search(line)
        if m:
            t, p, ev, a, b = int(m.group(1)), int(m.group(2)), m.group(3), int(m.group(4)), int(m.group(5))
            bot = bots[p]
            bot["ev"][ev] += 1
            if ev == "char":
                bot["kind"] = a // 1000
                bot["bold"] = (a % 1000) / 100.0 - 1.0
                bot["team"] = lean(b // 1000000 % 100)
                bot["reach"] = lean(b // 10000 % 100)
                bot["patient"] = lean(b // 100 % 100)
                bot["objective"] = lean(b % 100)
            elif ev == "char2":
                bot["ability"] = (a // 1000) / 100.0 - 1.0
                bot["form"] = (a % 1000) / 100.0 - 1.0
                bot["stubborn"] = (b // 1000) / 100.0
                bot["flank"] = (b % 1000) / 100.0 - 1.0
            elif ev == "mood":
                bot["moods"].append((t, a // 10, a % 10, b / 100.0))
            elif ev == "death":
                bot["deaths"] += 1
                if 0 <= a < 16:
                    bots[a]["kills"] += 1
            continue
        m = ST.search(line)
        if m:
            p = int(m.group(2))
            bots[p]["modes"][m.group(3)] += 1
            ed = int(m.group(4))
            if ed > 0 and m.group(3) == "engage":
                bots[p]["ed"].append(ed / 100.0)
    return bots


def main():
    for path in sys.argv[1:]:
        bots = read(path)
        print("=" * 150)
        print(path)
        print("%-3s %-10s %5s %5s %5s %5s %5s %5s | %5s %5s | %3s %3s | %6s %5s | %5s %5s %5s %5s | %5s %5s %5s %5s" % (
            "bot", "kind", "bold", "team", "reach", "patnt", "objtv", "flank", "abil", "form", "K", "D",
            "fights", "<6wu", "roam", "fight", "chase", "hold", "break", "hunts", "holds", "nades"))
        for p in sorted(bots):
            b = bots[p]
            if "kind" not in b:
                tag = "(no character)"
                b.update(kind=-1, bold=0, team=0, reach=0, patient=0, objective=0, flank=0, ability=0, form=0)
            else:
                tag = KINDS[b["kind"]] if 0 <= b["kind"] < len(KINDS) else "?"
            total = sum(b["modes"].values()) or 1
            ed = b["ed"]
            print("%-3d %-10s %+5.2f %+5.2f %+5.2f %+5.2f %+5.2f %+5.2f | %+5.2f %+5.2f | %3d %3d | %6s %4s%% | %4.0f%% %4.0f%% %4.0f%% %4.0f%% | %5d %5d %5d %5d" % (
                p, tag, b["bold"], b["team"], b["reach"], b["patient"], b["objective"], b["flank"], b["ability"], b["form"],
                b["kills"], b["deaths"],
                ("%.1f" % statistics.median(ed)) if ed else "-",
                ("%.0f" % (100.0 * sum(1 for d in ed if d < 6.0) / len(ed))) if ed else "-",
                100.0 * b["modes"]["roam"] / total, 100.0 * b["modes"]["engage"] / total,
                100.0 * b["modes"]["chase"] / total, 100.0 * b["modes"]["hold"] / total,
                b["ev"]["break"], b["ev"]["rhunt"] + b["ev"]["plan"],
                b["ev"]["hold"] + b["ev"]["perch"] + b["ev"]["settle"], b["ev"]["nade"]))
        changes = [(t, p, new, old, pay) for p in bots for (t, new, old, pay) in bots[p]["moods"]]
        if changes:
            print("changes of approach:")
            for t, p, new, old, pay in sorted(changes):
                print("   %5.0f s  bot %-2d  %s -> %s  (the old way paid %+.2f a life)" % (
                    t / 30.0, p, STANCE[old] if 0 <= old < 3 else "?", STANCE[new] if 0 <= new < 3 else "?", pay))
        # Does the leaning show? Rank correlation of each leaning with the behaviour it is meant to move.
        chars = [b for b in bots.values() if b.get("kind", -1) >= 0]
        if len(chars) >= 5:
            def corr(xs, ys):
                pairs = [(x, y) for x, y in zip(xs, ys) if y is not None]
                if len(pairs) < 5:
                    return None
                def rank(v):
                    order = sorted(range(len(v)), key=lambda i: v[i])
                    r = [0] * len(v)
                    for i, o in enumerate(order):
                        r[o] = i
                    return r
                rx, ry = rank([p[0] for p in pairs]), rank([p[1] for p in pairs])
                n = len(pairs)
                d2 = sum((a - b) ** 2 for a, b in zip(rx, ry))
                return 1.0 - 6.0 * d2 / (n * (n * n - 1))
            def share(b, mode):
                return b["modes"][mode] / float(sum(b["modes"].values()) or 1)
            checks = [
                ("reach against usual fight distance", [b["reach"] for b in chars],
                 [statistics.median(b["ed"]) if b["ed"] else None for b in chars]),
                ("bold against share of fights under 6 wu", [b["bold"] for b in chars],
                 [sum(1 for d in b["ed"] if d < 6.0) / float(len(b["ed"])) if b["ed"] else None for b in chars]),
                ("bold against time chasing", [b["bold"] for b in chars], [share(b, "chase") for b in chars]),
                ("patient against time holding", [b["patient"] for b in chars], [share(b, "hold") for b in chars]),
                ("bold against deaths", [b["bold"] for b in chars], [b["deaths"] for b in chars]),
            ]
            print("does it show (rank correlation, +1 fully, 0 not at all; one match is a small sample):")
            for name, xs, ys in checks:
                c = corr(xs, ys)
                print("   %-42s %s" % (name, ("%+.2f" % c) if c is not None else "too few"))


if __name__ == "__main__":
    main()
