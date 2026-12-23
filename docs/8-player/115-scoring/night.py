# Doc 115: an example night in real numbers. 12 people, 20 races in cups of 4, scored with the game's own points tables
# and its own VR formula (both read out of the game: doc 115 section 2). Places are drawn from a skill plus luck.
# python night.py [seed]   the example night;   python night.py many   averages over 2000 nights
import random, sys, statistics as st

# StaticR 0x8088BBC0: points by racer count (1-12), by place.
POINTS = [[15],[15,7],[15,8,2],[15,9,4,1],[15,9,5,2,1],[15,10,6,3,1,0],[15,10,7,5,3,1,0],[15,11,8,6,4,2,1,0],
          [15,11,8,6,4,3,2,1,0],[15,12,10,8,6,4,3,2,1,0],[15,12,10,8,6,5,4,3,2,1,0],[15,12,10,8,7,6,5,4,3,2,1,0]]
KNOTS = [0, 1, 8, 50, 125]  # 0x8088BB00

def curve(d):  # 0x80528A84: a cubic B-spline over the five knots
    x = (max(-9998, min(9998, d)) + 9998) * 0.00020004001271445304
    t = 0.0
    for i in range(-2, 7):
        a = abs(x - i)
        b = (3*a*a*a - 6*a*a + 4) / 6 if a < 1 else (2 - a)**3 / 6 if a <= 2 else 0
        t += b * KNOTS[max(0, min(4, i))]
    return t
def win(me, them): return int(curve(them - me))    # 0x80528CA4: what I gain by finishing ahead of them
def lose(me, them): return -int(curve(me - them))  # 0x80528D4C: what I lose by finishing behind
def vr_changes(order, vr):  # order: rated players by place (0x80529E08)
    out = {}
    for i, p in enumerate(order):
        c = sum(win(vr[p], vr[q]) if i < j else lose(vr[p], vr[q]) for j, q in enumerate(order) if j != i)
        out[p] = max(c, 1) if i == 0 and len(order) > 1 else c
    return out

SKILL = dict(Alex=1.6, Toni=1.1, Casey=.9, Quinn=.6, Riley=.4, Morgan=.1, Jordan=0, Guest=-.2, Jamie=.5, Sam=-.6, **{'DJ Max': -.9, 'xXSpeedXx': -1.4})
LUCK = 1.3
CUP, RACES = 4, 20
def there(p, r):  # race r (0-19): Jamie turns up for race 7, Sam goes home after race 14
    return not (p == 'Jamie' and r < 6 or p == 'Sam' and r >= 14)

def night(rng, vr=None):
    vr = dict(vr or {p: 5000 for p in SKILL if p != 'Guest'})
    log = []; cup = {}; total = {p: 0 for p in SKILL}
    for r in range(RACES):
        if r % CUP == 0: cup = {}
        order = sorted((p for p in SKILL if there(p, r)), key=lambda p: -(SKILL[p] + rng.gauss(0, LUCK)))
        pts = {p: POINTS[len(order)-1][i] for i, p in enumerate(order)}
        ch = vr_changes([p for p in order if p != 'Guest'], vr)
        for p in ch: vr[p] = max(1, min(9999, vr[p] + ch[p]))
        for p in order: cup[p] = cup.get(p, 0) + pts[p]; total[p] += pts[p]
        rank = sorted(cup, key=lambda p: (-cup[p], order.index(p) if p in order else 99))
        log.append(dict(order=order, pts=pts, ch=ch, vr=dict(vr), cup=dict(cup), rank=rank, total=dict(total)))
    return log
def cups(log): return [log[r] for r in range(CUP-1, len(log), CUP)]
def best3(log, upto=5):  # the night: each cup's place scored as a race, your best three cups count
    s = {p: [] for p in SKILL}
    for c in cups(log)[:upto]:
        for i, p in enumerate(c['rank']): s[p].append(POINTS[11][i])
    return {p: sum(sorted(v)[-3:]) for p, v in s.items()}

def best_possible(log, p):  # the night score of p after four cups, had they won the fifth
    s = sorted([POINTS[11][c['rank'].index(p)] for c in cups(log)[:4] if p in c['rank']] + [15])
    return sum(s[-3:])

if __name__ == '__main__':
    print('one win / loss against an equal: %+d / %+d' % (win(5000, 5000), lose(5000, 5000)))
    print('beating someone 1000 higher %+d, 1000 lower %+d; losing to someone 1000 lower %+d, higher %+d' % (win(5000,6000), win(5000,4000), lose(5000,4000), lose(5000,6000)))
    for n in (2, 5, 12): print(n, 'equal players:', list(vr_changes(range(n), {i: 5000 for i in range(n)}).values()))
    if sys.argv[1:] == ['many']:
        open_total, open_cup, alive, winners, sd, last = [], [], [], [], [], []
        big = []
        for k in range(2000):
            log = night(random.Random(k))
            for left in (12, 8, 4):  # who can still win the night's plain total with this many races left?
                t = log[RACES-left-1]['total']; top = max(t.values())
                open_total.append((left, sum(top - v <= 15*left*.6 for v in t.values())))
            for r in range(RACES):
                left = CUP-1 - r % CUP
                c = log[r]['cup']; top = max(c.values())
                if left: open_cup.append((left, sum(top - v < 15*left for v in c.values())))
            winners.append(len({c['rank'][0] for c in cups(log)})); alive.append(len({p for c in cups(log) for p in c['rank'][:3]}))
            b4 = best3(log, 4); topb = max(b4.values()); last.append(sum(1 for p in b4 if there(p, 19) and best_possible(log, p) >= topb))
            v = [x for p, x in log[-1]['vr'].items()]; sd.append(max(v)-min(v)); big += [abs(c) for l in log for c in l['ch'].values()]
        for left in (3, 2, 1): print('cup: with', left, 'races left, can still win it:', round(st.mean(n for l, n in open_cup if l == left), 1))
        for left in (12, 8, 4): print('plain night total: with', left, 'races left, within 60% of the points left:', round(st.mean(n for l, n in open_total if l == left), 1)) 
        print('different cup winners a night', st.mean(winners), ' different people in a cup top 3', st.mean(alive))
        print('best 3 cups: can still win the night before the last cup', st.mean(last))
        print('VR top to bottom after one night', st.mean(sd), ' mean change a race', st.mean(big), ' biggest', max(big))
        vr = None; spread = []
        for k in range(20):
            log = night(random.Random(9000+k), vr); vr = log[-1]['vr']; spread.append(dict(vr))
        for k in (0, 4, 9, 19): print('after night', k+1, {p: spread[k][p] for p in sorted(vr, key=lambda p: -SKILL[p])})
    else:
        log = night(random.Random(int(sys.argv[1]) if sys.argv[1:] else 1))
        for r, l in enumerate(log):
            print('race %2d ' % (r+1), ', '.join('%s %d/%+d' % (p, l['pts'][p], l['ch'].get(p, 0)) for p in l['order']))
            if r % CUP == CUP-1: print('  CUP %d:' % (r//CUP+1), ', '.join('%s %d' % (p, l['cup'][p]) for p in l['rank']))
        b = best3(log); t = log[-1]['total']
        for p in sorted(SKILL, key=lambda p: (-b[p], -t[p])): print('%-10s night %2d  total %3d  VR %s' % (p, b[p], t[p], log[-1]['vr'].get(p, '-')))
