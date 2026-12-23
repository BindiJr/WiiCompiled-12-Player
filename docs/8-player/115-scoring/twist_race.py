# Doc 115 section 10: what each cup twist would have paid in a recorded race (doc 114's race file).
# python twist_race.py <race.jsonl>   prints a row per racer; coins() is also used by twist_night.py
import json, sys
CAP = 5
PROPOSED = dict(one_throw=True, grudge=True, revenge_coin=2, shield_items=True)
ITEM = lambda e: e.get('o') and e['o'] != e['r']  # a hit with a known attacker who isn't the victim
def load(path):
    rows = [json.loads(l) for l in open(path, encoding='utf-8')]
    return rows[0], {r['racer']: r for r in rows if 'racer' in r and 'place' in r}, [r for r in rows if 'k' in r]
def coins(path, draft_step=2.0, giant_first=2, revenge_coin=1, grudge=False, one_throw=False, shield=5, shield_items=False):
    """{twist: {racer: coins before the cap}}, {racer: finishing place}"""
    head, racers, events = load(path)
    place = {}; last = {}; seen = set(); owed = set(); items = {r: 0 for r in racers}
    c = {t: {r: 0 for r in racers} for t in ('Bounty', 'Giant killer', 'Revenge', 'Slipstream', 'Untouchable')}
    for e in events:
        if e['k'] == 'place': place[e['r']] = e['p']
        if e['k'] != 'hit' or not ITEM(e): continue
        v, a = e['r'], e['o']; vp, ap = e['p'], e.get('op') or place.get(a, 99)
        key = (a, e['item'], e['t'] // 30)  # one throw that hits several: the same attacker and item within half a second
        again = key in seen and one_throw; seen.add(key); items[v] += e['item'] != 'lightning'
        if not again:
            c['Bounty'][a] += 1
            if vp < ap: c['Giant killer'][a] += giant_first if vp == 1 else 1
        # the last one who hit you, or (grudge) anyone who has hit you and you haven't paid back; once per hit taken
        if (a, v) in owed if grudge else last.get(a) == v: c['Revenge'][a] += revenge_coin; last.pop(a, 0); owed.discard((a, v))
        last[v] = a; owed.add((v, a))
    for r, s in racers.items():
        c['Slipstream'][r] = int(s['draftSec'] / draft_step); c['Untouchable'][r] = max(0, shield - (items[r] if shield_items else s['hitsTaken']))
    return c, {r: s['place'] for r, s in racers.items()}
if __name__ == '__main__':
    for path in sys.argv[1:]:
      for how, kw in (('as designed', {}), ('as proposed', PROPOSED)):
        head, racers, ev = load(path); c, pl = coins(path, **kw)
        print(how, end=': ')
        print(head['mode'], head['course'], head['racers'], 'racers,', head['laps'], 'laps, cut short' if head['cutShort'] else 'laps')
        print('%5s ' % 'place', ' '.join('%12s' % t for t in c), '   (before the cap of %d)' % CAP)
        for r in sorted(pl, key=pl.get): print('%5d ' % pl[r], ' '.join('%12d' % c[t][r] for t in c))
        n = len(pl); m = lambda t, k: sum(min(CAP, c[t][r]) for r in pl if k(pl[r]))
        print('%5s ' % 'mean', ' '.join('%12.1f' % (m(t, lambda p: 1) / n) for t in c), '   (after the cap)')
        for lab, k in (('1-4', lambda p: p <= 4), ('5-8', lambda p: 5 <= p <= 8), ('9-12', lambda p: p >= 9)):
            print('%5s ' % lab, ' '.join('%12.1f' % (m(t, k) / 4) for t in c))
