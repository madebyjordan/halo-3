#!/usr/bin/env python3
"""What share of their shots players and bots land, from the play recorder's shot records.

    python port/tools/botsim/accuracy.py [user|sim|<folder>] [--halves]

Every shot of every player in a match is recorded on the machine that hosts it (port/sdk/online/mp_bots_shots.inl):
who fired, with what, at whom, how far off, and whether it landed on an enemy. This prints the share landed for
people and for bots: by weapon, by distance, by how fast the target was crossing the view, and for the first shots
at a new target against the later ones. Folders of uploaded recordings (*.rec.gz) are read too.

--halves splits the bots into even and odd player numbers: in a simulation run with --ab, the odd ones have the
behaviours under test turned off.
"""
import glob
import gzip
import os
import sys

import playrec as P

RANGES = [(0, 5), (5, 10), (10, 17), (17, 30), (30, 999)]
SPEEDS = [(0, 0.5), (0.5, 1.5), (1.5, 2.5), (2.5, 99)]


def load_any(folder):
    matches = P.load(folder)
    for path in sorted(glob.glob(os.path.join(folder, "*.rec.gz"))):
        data = gzip.open(path, "rb").read()
        m = P.Match(os.path.basename(path))
        at = 0
        while at + P.HEADER.size <= len(data) and data[at:at + 4] == b"BREC":
            h = P.HEADER.unpack_from(data, at)
            sizes = {1: P.SELF.size, 3: P.EVENT.size, 4: P.WEAPON.size, 5: h[18]}
            m.header = dict(map_id=h[3], engine=h[5], team_game=h[8], authority=h[9], self_abs=h[12])
            p, end = at + h[2], min(len(data), at + h[2] + h[11])
            while p < end:
                kind = data[p]
                if kind == 2:
                    p += P.WORLD.size + data[p + 1] * P.OTHER.size
                elif kind == 4:
                    r = P.WEAPON.unpack_from(data, p)
                    m.weapons[r[4]] = (r[1], r[2]) + r[5:15]
                    p += P.WEAPON.size
                elif kind == 5 and h[18] == P.SHOT.size:
                    m.shots.append(P.shot_of(P.SHOT.unpack_from(data, p)))
                    p += h[18]
                elif sizes.get(kind):
                    p += sizes[kind]
                else:
                    break
            at += h[2] + h[11]
        if m.shots:
            matches.append(m)
    return matches


def pct(a):
    return "%5d  %3.0f%%" % (a[0], 100.0 * a[1] / a[0]) if a[0] else "    -     -"


def report(matches, groups):
    """groups: [(title, keep(shot) -> bool)]"""
    names = {}
    table = {}  # (section, row) -> {group: [fired, landed]}

    def add(section, row, g, landed):
        a = table.setdefault((section, row), {}).setdefault(g, [0, 0])
        a[0] += 1
        a[1] += landed

    for m in matches:
        name = {d: P.weapon_name(w) for d, w in m.weapons.items()}
        last = {}   # abs -> (tick, target) of its shot before
        run = {}    # abs -> shots in a row at this target
        for s in sorted(m.shots, key=lambda s: s["tick"]):
            w = name.get(s["weapon"], "kind %d" % s["kind"])
            names[w] = names.get(w, 0) + 1
            landed = 1 if (s["state"] & P.H_ENEMY) else 0
            prev = last.get(s["abs"])
            fresh = prev is None or s["tick"] - prev[0] > 45 or prev[1] != s["target"]
            run[s["abs"]] = 1 if fresh else run.get(s["abs"], 0) + 1
            last[s["abs"]] = (s["tick"], s["target"])
            for g, (title, keep) in enumerate(groups):
                if not keep(s):
                    continue
                add("all", "every shot", g, landed)
                add("weapon", w, g, landed)
                if s["target"] < 0:
                    add("aimed", "at nobody (none within 25 degrees)", g, landed)
                    continue
                add("aimed", "at someone in sight" if s["state"] & P.H_SIGHT else "at someone out of sight", g, landed)
                if w in ("battle rifle", "assault rifle"):
                    for lo, hi in RANGES:
                        if lo <= s["dist"] < hi:
                            add(w + " by distance", "%2d-%d wu" % (lo, hi), g, landed)
                    for lo, hi in SPEEDS:
                        if lo <= s["target_speed"] < hi:
                            add(w + " by target crossing speed", "%.1f-%.1f wu/s" % (lo, hi), g, landed)
                    add(w + " first shots", "first 3 at a target" if run[s["abs"]] <= 3 else "later shots", g, landed)
                    for lo, hi in [(0, 1), (1, 2), (2, 3), (3, 5), (5, 99)]:
                        if lo <= s["err"] < hi:
                            add(w + " by crosshair error", "%d-%d degrees" % (lo, hi), g, landed)
    print("%-44s" % "" + "".join("%-16s" % t for t, _ in groups))
    print("%-44s" % "" + "".join("%-16s" % "shots  landed" for _ in groups))
    section = None
    for (sec, row), cells in sorted(table.items(), key=lambda kv: (kv[0][0], -sum(a[0] for a in kv[1].values()))
                                    if kv[0][0] == "weapon" else (kv[0][0], kv[0][1])):
        if sec != section:
            section = sec
            print("\n" + sec)
        if sec == "weapon" and sum(a[0] for a in cells.values()) < 30:
            continue
        print("  %-42s" % row + "".join("%-16s" % pct(cells.get(g, [0, 0])) for g in range(len(groups))))


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    folder = P.folder_of(args[0] if args else "user")
    matches = [m for m in load_any(folder) if m.shots]
    if not matches:
        print("no shot records in", folder, "(recordings from before shots were counted, or not the host's)")
        return
    print("%d matches, %d shots, from %s\n" % (len(matches), sum(len(m.shots) for m in matches), folder))
    if "--halves" in sys.argv:
        groups = [("bots, even", lambda s: s["state"] & P.H_BOT and s["abs"] % 2 == 0),
                  ("bots, odd (off)", lambda s: s["state"] & P.H_BOT and s["abs"] % 2 == 1),
                  ("people", lambda s: not s["state"] & P.H_BOT)]
    else:
        groups = [("people", lambda s: not s["state"] & P.H_BOT), ("bots", lambda s: s["state"] & P.H_BOT)]
    report(matches, groups)


if __name__ == "__main__":
    main()
