# Doc 115 section 10: the example night (night.py, 12 people, 5 cups of 4) with the cup twist's coins on top.
# Coins come from ONE recorded race of 12 CPUs (twist_race.py), handed out in three ways, because one race can't say how
# coins and skill go together:  place = the coins of the racer who finished about there;  luck = any racer's coins;
# skill = the best player always gets the most coins (the worst case for the weaker players).
# python twist_night.py <race.jsonl> [nights]
import functools, random, statistics as st, sys, night as N, twist_race as T
WEAK = sorted(N.SKILL, key=N.SKILL.get)[:4]; LAST = WEAK[0]; BEST = max(N.SKILL, key=N.SKILL.get)
def pots(path, **kw):
    c, pl = T.coins(path, **kw); order = sorted(pl, key=pl.get)
    return {t: [min(T.CAP, c[t][r]) for r in order] for t in c}  # coins by finishing place
def deal(rng, order, pot, how):
    n = len(order)
    if how == 'luck': k = rng.sample(range(12), n); return {p: pot[k[i]] for i, p in enumerate(order)}
    if how == 'skill': s = sorted(rng.sample(pot, n), reverse=True); return dict(zip(sorted(order, key=lambda p: -N.SKILL[p]), s))
    return {p: pot[max(0, min(11, round(i * 11 / (n - 1) + rng.gauss(0, 1))))] for i, p in enumerate(order)}
the_night = functools.cache(lambda seed: N.night(random.Random(seed)))
plain = functools.cache(lambda seed: play(seed, None, 'place'))
def play(seed, pot_of, how):
    """the cups' winners and tables, with coins"""
    log = the_night(seed); rng = random.Random(seed + 77777); out = []; total = {p: 0 for p in N.SKILL}
    names = sorted(pot_of) if pot_of else []
    for c in range(5):
        cup = {}; coin = {}; pot = pot_of[rng.choice(names)] if names else None; before = None
        for r in range(4):
            l = log[c * 4 + r]; d = deal(rng, l['order'], pot, how) if pot else {}
            if r == 3: before = dict(cup)
            for p in l['order']: cup[p] = cup.get(p, 0) + l['pts'][p] + d.get(p, 0); coin[p] = coin.get(p, 0) + d.get(p, 0); total[p] += l['pts'][p] + d.get(p, 0)
        order = log[c * 4 + 3]['order']
        rank = sorted(cup, key=lambda p: (-cup[p], order.index(p) if p in order else 99))
        out.append(dict(rank=rank, cup=cup, coin=coin, before=before))
    won = {p: 0 for p in N.SKILL}
    for c, x in zip(out, (1, 1, 1, 1, 2)): won[c['rank'][0]] += x
    return out, max(N.SKILL, key=lambda p: (won[p], total[p]))
def study(label, pot_of, how, nights):
    best = change = cups = weakwin = most = 0; lastgain = []; bestgain = []; place = []; alive = []; places0 = []
    for k in range(nights):
        a, w = play(k, pot_of, how); b, _ = plain(k); best += w == BEST
        for x, y in zip(a, b):
            cups += 1; change += x['rank'][0] != y['rank'][0]; weakwin += x['rank'][0] in WEAK
            lastgain.append(x['coin'].get(LAST, 0) / 4); bestgain.append(x['coin'].get(BEST, 0) / 4)
            m = max(x['coin'].values()); t = [p for p in x['coin'] if x['coin'][p] == m]; most += sum(p in WEAK for p in t) / len(t)
            place.append(x['rank'].index(LAST) + 1); places0.append(y['rank'].index(LAST) + 1)
            top = max(x['before'].values()); alive.append(sum(top - v < 15 + (T.CAP if pot_of else 0) for v in x['before'].values()))
    pc = lambda v, n: '%4.1f%%' % (100 * v / n)
    print('%-34s best racer wins the night %s | coins change the cup winner %s | bottom four win a cup %s | coins a race: best %.1f last %.1f | last player\'s cup place %.1f | bottom four have most coins %s' %
          (label, pc(best, nights), pc(change, cups), pc(weakwin, cups), st.mean(bestgain), st.mean(lastgain), st.mean(place), pc(most if pot_of else 0, cups)))
if __name__ == '__main__':
    path = sys.argv[1]; nights = int(sys.argv[2]) if sys.argv[2:] else 1000
    print('best racer: %s, weakest: %s, bottom four: %s; %d nights each' % (BEST, LAST, ', '.join(WEAK), nights))
    study('no twist', None, 'place', nights)
    for lab, kw in (('as designed', {}), ('as proposed', T.PROPOSED)):
        p = pots(path, **kw); print('--', lab)
        for how in ('place', 'luck', 'skill'): study('random twist, coins by ' + how, p, how, nights)
        for t in p: study(t + ', by place', {t: p[t]}, 'place', nights)
