"""What two linked games disagreed about first (docs/8-player/130-rollback.md section 12).

  python Launcher/Compare-LinkTrace.py <folder with side0.trace and side1.trace> [how many]

One line for each thing that differs, by the step it first did: the race's checksum, the statistics, a racer, and from a run with
Test-Link.ps1 -Deep the cameras (cam), which coins are in view (coins), the coin groups (g what the culling goes by, e the manager's
own words, o the object's state) and the rest of the coin manager (c)."""
import os
import sys


def name(k, word):
    return word.split("=")[0] if "=" in word else {0: "step", 1: "stage", 2: "race checksum", 3: "statistics"}.get(k, "racer %d" % (k - 3))


def main():
    folder, most = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 12
    first = {}
    with open(os.path.join(folder, "side0.trace")) as a, open(os.path.join(folder, "side1.trace")) as b:
        for x, y in zip(a, b):
            if x == y or not x.endswith("\n") or not y.endswith("\n"):
                continue  # (the last line may be cut short)
            x, y = x.split(), y.split()
            for k, (p, q) in enumerate(zip(x, y)):
                if p != q and not p.startswith("event="):
                    first.setdefault(name(k, p), (x[0], p, q))
            p, q = ([w for w in side if w.startswith("event=")] for side in (x, y))
            if p != q:
                first.setdefault("event", (x[0], " ".join(p), " ".join(q)))
    for what, (step, p, q) in sorted(first.items(), key=lambda t: int(t[1][0]))[:most]:
        print("step %s, %s: %s  other %s" % (step, what, p[:110], q[:110]))
    if not first:
        print("nothing differs")


main()
