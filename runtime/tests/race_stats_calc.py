#!/usr/bin/env python3
"""The rules of src/hle/race_stats_calc.cpp again, checked against the totals the game saved in the race files.

  python race_stats_calc.py <race files...>              each racer's totals must equal the saved ones; prints what doesn't
  python race_stats_calc.py --exe <tests exe> <files...>  also: the C++ must print the same, on these files and on a made-up
                                                         season of them (names, nights), nemesis included

The rules' numbers are read from race_stats_calc.h, so they can't differ. Reads the files, writes only a temporary folder.
"""
import argparse, collections, datetime, json, math, pathlib, re, subprocess, sys, tempfile

HEADER = pathlib.Path(__file__).resolve().parent.parent / 'src' / 'hle' / 'race_stats_calc.h'
R = {k: float(v) for k, v in re.findall(r'^    (?:double|int) (\w+) = ([\d.]+);', HEADER.read_text('utf8').split('struct Rules')[1].split('};')[0], re.M)}
CAUSES = 'green red banana fake bomb blue lightning pow star mega bullet other'.split()
CONTACT = {3: 'star', 6: 'bullet', 13: 'mega'}


def calculate(text):
    race, racers, ev = None, {}, []
    for line in text.split('\n'):
        try:
            e = json.loads(line)
        except ValueError:
            continue
        if 'k' in e:
            if e.get('r') in racers:
                ev.append(e)
        elif e.get('type') == 'race':
            race = e
        elif 'racer' in e:
            racers[e['racer']] = e
    if not race or not racers:
        return None
    out = {n: collections.Counter() for n in racers}
    line, steps = {}, {}
    for n, r in racers.items():
        steps[n] = s = round(r['raceSec'] * 60)
        p = [e for e in ev if e['k'] == 'place' and e['r'] == n]
        t = [(1, p[0]['n'] if p else r['place'])]
        for i, e in enumerate(p):
            t.append((e['t'], e['p'] if e['p'] != e['n'] else p[i + 1]['n'] if i + 1 < len(p) else r['place']))
        line[n] = t
        held, o, last = 0, out[n], min(s + 1, max(race['steps'], s))
        for i, (a, place) in enumerate(t):
            b = t[i + 1][0] if i + 1 < len(t) else last + 1
            o['in', place] += max(0, min(b, s + 1) - a)
            if min(b, last + 1) - a < 60 or place == held:
                continue
            if held:
                o['gained' if place < held else 'lost'] += abs(place - held)
            held = place
            o['best'] = min(o['best'] or place, place)
            o['worst'] = max(o['worst'], place)
    at = lambda n, step: [p for s, p in line[n] if s <= step or s == 1][-1]
    mates = lambda a, b: a != b and racers[a].get('team') and racers[a].get('team') == racers[b].get('team')
    uses, hits, falls = [], [], collections.defaultdict(list)
    for e in ev:
        o, k, n, other = out[e['r']], e['k'], e['n'], e.get('o') if e.get('o') in racers else 0
        if k == 'got':
            o['got'] += 1
        elif k in ('used', 'lost'):
            o['items ' + k] += n
            o['blue sent'] += n if k == 'used' and e['item'] == 'blue' else 0
            if k == 'used' and e['item'] in CONTACT.values():
                uses.append((e['t'], e['r'], e['item']))
        elif k in ('fall', 'mt', 'trick', 'wall'):
            o[k] += 1
            if k == 'fall':
                falls[e['r']].append(e['t'])
        elif k == 'hit':
            o['hits written'] += 1
            if other:
                out[other]['self written' if other == e['r'] else 'dealt written'] += 1
            h = dict(t=e['t'], v=e['r'], a=other or 0, c=e.get('item') if e.get('item') in CAUSES else 'other', n=n, ok=True, x='x' in e, e=e)
            if h['x']:
                h['ok'] = e['x'] >> 8 & 255 != 0
                if (e['x'] & 255) + 1 in racers:
                    h['a'], h['c'] = (e['x'] & 255) + 1, CONTACT.get(n, 'other')
            hits.append(h)
    before, owed, pairs = {}, set(), collections.defaultdict(collections.Counter)
    for h in hits:
        v = h['v']
        if not h['x']:
            if not h['a'] and h['n'] in CONTACT:
                by = {r for t, r, i in uses if i == CONTACT[h['n']] and r != v and 0 <= h['t'] - t <= R['oldContactSteps']}
                if len(by) == 1:
                    h['a'], h['c'] = by.pop(), CONTACT[h['n']]
            if any(r == v and 0 <= h['t'] - t <= R['oldStarSteps'] for t, r, i in uses):
                h['ok'] = False
            b = before.get(v)
            if b and h['t'] - b['t'] < R['oldSpinSteps'] and (b['n'] != 0 or h['n'] == 0):
                h['ok'] = False
        h['place'] = at(v, h['t'])
        h['rev'] = False
        if h['ok']:
            before[v] = h
            if h['a'] and h['a'] != v and not mates(h['a'], v):
                h['rev'] = (h['a'], v) in owed
                owed.discard((h['a'], v))
                owed.add((v, h['a']))
    for i, h in enumerate(hits):
        v, a = h['v'], h['a']
        o = out[v]
        if not h['ok']:
            o['refused'] += 1
            if a and a != v:
                pairs[a, v]['refused'] += 1
            continue
        stop = min([steps[v] + 1] + [g['t'] for g in hits[i + 1:] if g['v'] == v and g['ok']][:1])
        lost = max([0] + [p - h['place'] for s, p in line[v] if h['t'] < s <= h['t'] + R['costlySteps'] and s < stop])
        fell = any(h['t'] <= f <= h['t'] + R['fallSteps'] and f < stop for f in falls[v])
        o['taken'] += 1
        o['lost to hits'] += lost
        if a == v:
            o['self'] += 1
        elif a:
            out[a]['dealt'] += 1
            out[a]['revenges'] += h['rev']
            pairs[a, v].update({h['c']: 1, 'costly': int(fell or lost >= R['costlyPlaces']), 'places': lost, 'revenge': int(h['rev'])})
    for b, rb in racers.items():
        for a, ra in racers.items():
            if race['mode'] in ('balloon', 'coin') or not (ra['finished'] and rb['finished']) or ra['place'] != rb['place'] - 1 or mates(a, b):
                continue
            back = max(1, steps[b] + 1 - R['latePassSteps'])
            close, late = rb['timeMs'] - ra['timeMs'] < R['closeMs'], at(a, back) > at(b, back)
            if close or late:
                pairs[a, b].update({'close': int(close), 'late': int(late)})
    return race, racers, out, pairs, mates, hits, at


def points(calc, a, b):
    race, racers, _, pairs, mates = calc[:5]
    if a == b or mates(a, b):
        return 0.0
    p = pairs.get((a, b), {})
    n = sum(p.get(c, 0) * (R['bluePoints'] if c == 'blue' else R['areaPoints'] if c in ('lightning', 'pow') else R['hitPoints']) for c in CAUSES)
    n += p.get('costly', 0) * R['costlyPoints'] + (R['closePoints'] if p.get('close') or p.get('late') else 0)
    if race.get('suddenDeath') and racers[a]['place'] == 1:
        n += R['suddenDeathPoints']
    return min(n, R['raceCap'])


class Rivals:
    def __init__(self):
        self.rows, self.tonight, self.last, self.nemesis, self.victim = {}, set(), None, {}, {}

    def add(self, stamp, calc):
        when = datetime.datetime.strptime(stamp, '%Y-%m-%d_%H-%M-%S')
        if self.last and (when - self.last).total_seconds() > R['nightGapHours'] * 3600:
            self.settle()
            self.tonight = set()
        self.last = when
        ids = {n: r['tag']['id'] for n, r in calc[1].items() if (r.get('tag') or {}).get('id')}
        for b in set(ids.values()) - self.tonight:
            self.tonight.add(b)
            for (_, v), row in self.rows.items():
                if v == b:
                    row[0] *= .5 ** (1 / R['halfNights'])
                    row[1] *= .5 ** (1 / R['halfNights'])
        for a in ids:
            for b in ids:
                if ids[a] != ids[b] and not calc[4](a, b):
                    row, n = self.rows.setdefault((ids[a], ids[b]), [0., 0., 0., 0]), points(calc, a, b)
                    row[:] = row[0] + n, row[1] + 1, row[2] + n, row[3] + 1

    def settle(self):
        total = lambda f: [sum(r[i] for k, r in self.rows.items() if f(k)) for i in (0, 1)]
        everyone, on, by = total(lambda k: True), {}, {}
        for i in {x for k in self.rows for x in k}:
            on[i], by[i] = total(lambda k: k[1] == i), total(lambda k: k[0] == i)
        scores, group, extra = {}, everyone[0] / max(everyone[1], 1e-9), R['averageRaces']
        for (a, b), r in self.rows.items():
            if r[3] < R['minRaces'] or r[2] < R['minPoints'] or not on[b][0] or not {a, b} & self.tonight:
                continue
            mean = on[b][0] / on[b][1]
            rate = (r[0] + extra * mean) / (r[1] + extra)
            personal = rate / mean / math.sqrt((by[a][0] - r[0] + extra * group) / (by[a][1] - r[1] + extra) / group)
            if rate >= mean and personal >= R['minPersonal']:
                scores[a, b] = personal
        for i in self.tonight:
            best = max(((s, a) for (a, b), s in scores.items() if b == i), default=None)
            old = self.nemesis.get(i)
            if best and old and (old[1], i) in scores and best[0] < scores[old[1], i] * R['keepLead']:
                best = scores[old[1], i], old[1]
            self.nemesis[i] = best
            self.victim[i] = max(((s, b) for (a, b), s in scores.items() if a == i), default=None)


def lines(name, calc):
    _, racers, out, pairs = calc[:4]
    yield 'file ' + name
    for n in racers:
        o = out[n]
        yield ' '.join(map(str, ['racer', n] + [o[k] for k in ('hits written', 'dealt written', 'self written', 'fall', 'mt', 'trick', 'wall', ('in', 1), 'best', 'worst', 'gained',
              'lost', 'got', 'items used', 'items lost', 'blue sent', 'taken', 'refused', 'dealt', 'self', 'lost to hits', 'revenges')] + [o['in', p] for p in range(1, 13)]))
    for a, b in sorted(pairs):
        p = pairs[a, b]
        yield ' '.join(map(str, ['pair', a, b] + [p[k] for k in ('costly', 'places', 'revenge', 'refused', 'close', 'late')] + ['%.1f' % points(calc, a, b)] + [p[c] for c in CAUSES]))


SAVED = {'hitsTaken': 'hits written', 'hitsDealt': 'dealt written', 'selfHits': 'self written', 'falls': 'fall', 'miniTurbos': 'mt', 'tricks': 'trick', 'walls': 'wall', 'firstSec': ('in', 1),
         'bestPlace': 'best', 'worstPlace': 'worst', 'placesGained': 'gained', 'placesLost': 'lost', 'itemsGot': 'got', 'itemsUsed': 'items used', 'itemsLost': 'items lost', 'blueShellsSent': 'blue sent'}


def compare_exe(exe, files, mine, what):
    theirs = subprocess.run([str(pathlib.Path(exe).resolve())] + [f.name for f in files], cwd=files[0].parent, capture_output=True, text=True, check=True).stdout.splitlines()
    wrong = [(a, b) for a, b in zip(mine, theirs) if a != b]
    print(f'C++ and Python, {what}: {len(theirs)} lines, {len(wrong) + abs(len(mine) - len(theirs))} differ')
    for a, b in wrong[:5]:
        print('  python', a, '\n  c++   ', b)
    return not wrong and len(mine) == len(theirs)


def season(files, folder):
    """The same races with made-up names, 40 nights of 10, everyone in a seat of their own and 14 names taking turns."""
    paths = []
    for night in range(40):
        for race in range(10):
            text = files[(night * 10 + race) % len(files)].read_text('utf8').split('\n')
            for i, l in enumerate(text):
                if '"racer":' in l and not l.startswith('{"t"') and '"type"' not in l:
                    r = json.loads(l)
                    if r['racer'] <= 8:
                        who = r['racer'] if (night + r['racer']) % 5 else r['racer'] + 6
                        text[i] = l.replace('"racer":', f'"tag":{{"id":"{who:016x}","name":"N{who}"}},"racer":', 1)
            day = datetime.datetime(2026, 1, 1, 20) + datetime.timedelta(days=night * 7, minutes=race * 6)
            paths.append(folder / (day.strftime('%Y-%m-%d_%H-%M-%S') + '_vs_made-up.jsonl'))
            paths[-1].write_text('\n'.join(text), 'utf8', newline='\n')
    return paths


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--exe')
    ap.add_argument('files', nargs='+', type=pathlib.Path)
    args = ap.parse_args()
    calcs = [calculate(f.read_text('utf8')) for f in args.files]
    good, bad, n = collections.Counter(), collections.Counter(), 0
    places = collections.Counter()
    for f, c in zip(args.files, calcs):
        for r, saved in c[1].items():
            n += 1
            for key, own in SAVED.items():
                mine = c[2][r][own]
                same = '%.2f' % (mine / 60) == '%.2f' % saved[key] if key == 'firstSec' else mine == saved[key]
                (good if same else bad)[key] += 1
                if not same:
                    print(f'  {f} racer {r} {key}: saved {saved[key]}, worked out {mine}')
        for h in c[5]:  # the places written into the hits
            places['victim', h['place'] == h['e']['p']] += 1
            if h['e'].get('op') and h['e'].get('o'):
                places['attacker', c[6](h['e']['o'], h['t']) == h['e']['op']] += 1
    print(f'{len(args.files)} files, {n} racers')
    for key in SAVED:
        print(f'  {key:15} {good[key]} of {n}' + ('' if not bad[key] else '  <- WRONG'))
    print('  places at a hit:', ', '.join(f'{w} {places[w, True]} of {places[w, True] + places[w, False]}' for w in ('victim', 'attacker')))
    hits = [h for c in calcs for h in c[5]]
    print(f"  hits: {len(hits)}, refused {sum(not h['ok'] for h in hits)}, by a star, mega or bullet with a name {sum(h['c'] in CONTACT.values() and h['a'] > 0 for h in hits)}")
    ok = not bad and not places['victim', False] and not places['attacker', False]
    if args.exe:
        mine = [l for f, c in zip(args.files, calcs) for l in lines(f.name, c)]
        got = subprocess.run([args.exe] + [str(f) for f in args.files], capture_output=True, text=True, check=True).stdout.splitlines()
        got = [l for l in got if l.split()[0] in ('file', 'racer', 'pair')]
        differ = sum(a != b for a, b in zip(mine, got)) + abs(len(mine) - len(got))
        print(f'C++ and Python, these files: {len(got)} lines, {differ} differ')
        for a, b in [(a, b) for a, b in zip(mine, got) if a != b][:5]:
            print('  python', a, '\n  c++   ', b)
        ok &= differ == 0
        with tempfile.TemporaryDirectory() as folder:
            paths, rivals, mine = season(args.files, pathlib.Path(folder)), Rivals(), []
            for p in paths:
                c = calculate(p.read_text('utf8'))
                mine += lines(p.name, c)
                rivals.add(p.name[:19], c)
            rivals.settle()
            for i in sorted({x for k in rivals.rows for x in k}):
                a, v = rivals.nemesis.get(i), rivals.victim.get(i)
                mine.append(f"nemesis {i} {a[1] if a else '-'} {a[0] if a else 0:.6f} {v[1] if v else '-'}")
            print('  made-up season:', sum(1 for l in mine if l.startswith('nemesis') and l.split()[2] != '-'), 'names have a nemesis')
            ok &= compare_exe(args.exe, paths, mine, 'a made-up season of 400')
    print('all match' if ok else 'NOT ALL MATCH')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
