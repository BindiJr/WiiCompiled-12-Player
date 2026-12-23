# Doc 115 section 4: which rule for the night's winner stays open longest? 3000 example nights, five cups of 4.
import random, statistics as st, night as N
DOUBLE = [1, 1, 1, 1, 2]
def won(log, k, weights=(1,)*5):
    w = {p: 0 for p in N.SKILL}
    for c, x in list(zip(N.cups(log), weights))[:k]: w[c['rank'][0]] += x
    return w
def placed(log, k, weights=(1,)*5):  # each cup's top 3 score 3, 2, 1
    w = {p: 0 for p in N.SKILL}
    for c, x in list(zip(N.cups(log), weights))[:k]:
        for i in range(3): w[c['rank'][i]] += (3 - i) * x
    return w
RULES = {  # name: (score after k cups, the most the last cup can add)
    'points all night': (lambda l, k: l[4*k-1]['total'], 60),
    'most cups won': (won, 1),
    'most cups won, last counts double': (lambda l, k: won(l, k, DOUBLE), 2),
    'cup top 3 score 3-2-1': (placed, 3),
    'cup top 3 score 3-2-1, last double': (lambda l, k: placed(l, k, DOUBLE), 6)}
logs = [N.night(random.Random(k)) for k in range(3000)]
for name, (f, most) in RULES.items():
    change = opened = tied = jamie = best = 0; can = []
    for l in logs:
        key = lambda k: (lambda p, s=f(l, k), t=l[4*k-1]['total']: (s[p], t[p]))
        a, b = f(l, 4), f(l, 5); win = max(b, key=key(5)); lead = max(a, key=key(4)); top = max(a.values())
        n = sum(a[p] + most >= top for p in a if N.there(p, 19)); can.append(n)
        change += win != lead; opened += n > 1; tied += sum(v == max(b.values()) for v in b.values()) > 1; jamie += win == 'Jamie'; best += win == 'Alex'
    pc = lambda x: '%2d%%' % round(100 * x / len(logs))
    print('%-36s winner changes in last cup %s  still open before it %s (%.1f people)  tied %s  Jamie wins %s  Alex wins %s' % (name, pc(change), pc(opened), st.mean(can), pc(tied), pc(jamie), pc(best)))
l = logs[1]
for name, (f, _) in RULES.items(): print(name, '| before last cup', sorted(((v, p) for p, v in f(l, 4).items() if v), reverse=True)[:4], '| end', sorted(((v, p) for p, v in f(l, 5).items() if v), reverse=True)[:4])
