#!/usr/bin/env python3
"""Refreshes the measured half of Launcher/check-map.json (doc 118) from the logs test games left behind.

  python Launcher/Update-CheckMap.py                 # durations, settings, log lines
  python Launcher/Update-CheckMap.py --dry-run       # say what would change

Hand-written in check-map.json and never touched here: always, wide, rules, and each case's feature, note, alone and
referenceOnly. Written here:
  cases.<name>   players, screens, tvs, mode, start, cpus, twist (from Pre-Playtest-Check.ps1's table and the logs) and
                 secs / runs: the median time of its passing runs, null when there is none (never a guess).
  reach, sets    a log line that only one source file prints, and the set of cases whose passing runs printed it: proof that
                 the case ran that code. The picker matches it with the functions a branch changed.
Logs: %LOCALAPPDATA%/Programs/WiiCompiled/TestRuns (Test-Slot.ps1 keeps them for 4 days), the newest KEEP passing runs
per case. A case without a run there keeps what the map already has.
"""
import argparse, collections, glob, json, os, re, statistics, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
MAP = os.path.join(HERE, 'check-map.json')
KEEP = 4
MIN_FRAGMENT = 10
SPEC = re.compile(r'%[-+ #0-9.*]*(?:hh|h|ll|l|z|j|t)?[a-zA-Z%]|\{[^}]*\}|\\.')
LITERAL = re.compile(r'"((?:[^"\\\n]|\\.)*)"')

DUMP = r'''
param($f)
$t=$null;$e=$null
$ast=[Management.Automation.Language.Parser]::ParseFile($f,[ref]$t,[ref]$e)
$EndRaceAfter=30; $on=$false
foreach($s in $ast.EndBlock.Statements){ $x=$s.Extent.Text
 if($x.StartsWith('$race =')){$on=$true}
 if($x.StartsWith('if ($Quick')){break}
 if($on){ . ([scriptblock]::Create($x)) } }
ConvertTo-Json -Depth 5 @($cases | % { [pscustomobject]@{name=$_.Name;env=$_.Env;args=($_.Args -join ' ');screens=$_.Screens;until=$_.Until;expect=@($_.Expect | ? {$_})} })
'''


def case_table():
    """The cases as Pre-Playtest-Check.ps1 defines them (its table is run, nothing else of the script)."""
    import tempfile
    with tempfile.NamedTemporaryFile('w', suffix='.ps1', delete=False) as f:
        f.write(DUMP)
    try:
        out = subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', f.name,
                              os.path.join(HERE, 'Pre-Playtest-Check.ps1')], capture_output=True, check=True).stdout
    finally:
        os.unlink(f.name)
    return {c['name']: c for c in json.loads(out.decode('utf-8', 'replace'))}


def settings(c, text):
    """Players, screens, TVs, mode, how it starts, CPUs and twist: from the case's switches, then what its log said."""
    e, a = c['env'], c['args']
    s = {}
    fe = e.get('MKW_FRONT_END') == '1'
    s['start'] = ('front end' if fe else 'menu walk' if 'MKW_MENU_BOOT' in e else
                  'timed presses' if 'MKW_EXP_PAD1_SCRIPT' in e else 'race')
    m = re.search(r'--race-players=(\d+)', a)
    players = e.get('MKW_FRONT_END_PLAYERS') or e.get('MKW_TEST_MENU_PLAYERS') or ('12' if fe or 'MKW_TWELVE_VIEW' in e else None)
    s['players'] = int(players) if players else (8 if 'MKW_EIGHT_VIEW_PADS' in e else int(m[1]))
    s['screens'] = c['screens']
    s['tvs'] = 2 if e.get('MKW_TEST_DISPLAYS') == '2' or 'MKW_DUAL_DISPLAY' in e else 1
    rules = e.get('MKW_MENU_RULES', '')
    fm = {'0': 'race', '1': 'teams', '2': 'battle', '3': 'coin'}.get(e.get('MKW_TEST_FRONT_END_MODE', '0'))
    s['mode'] = (fm if fe else 'coin' if '=coin' in a or 'mode=coin' in rules else
                 'battle' if '=balloon' in a or 'mode=battle' in rules else 'teams' if 'mode=teams' in rules else 'race')
    cpus = set(re.findall(r'CPUs (on|off)', text))
    s['cpus'] = '/'.join(sorted(cpus, reverse=True)) if cpus else 'off' if 'cpu=none' in rules else 'on'
    # (only a race that reached its end line: the podium after a cup counts as a short "race" of its own)
    racers = sorted({int(x) for x in re.findall(r'race: twist \w+, (\d+) racers(?:(?!race: twist)[\s\S])*?race end: twist', text)})
    s['twist'] = f"{', '.join(map(str, racers))} racers" if racers else 'no'
    return s


def judge(c, text, folder):
    """Passed, by the rules of Pre-Playtest-Check.ps1 (all but its coin matrix and forbidden lines)."""
    if c['until']:
        if not re.search(c['until'], text): return False
    elif 'test: ending the race' not in text: return False
    if re.search(r'unmapped guest touch(?!es)|guest NULL pointer dereference: \w+ at 0x|Runtime error|was written past its end', text): return False
    if re.search(r'(?m)^.*\bERROR\b.*$', text) or glob.glob(os.path.join(folder, 'crash*')): return False
    return all(re.search(x, text) for x in c['expect'])


def as_defined(c, text):
    """The run used the case's own switches: a worker's run with others (a twist, a longer race) would tell another story."""
    ran = {k: v for k, v in re.findall(r'(?m)^\[runtime\] env: (MKW_\w+|AURORA_\w+)=(.*?) \((?!implied)[^()]*\)\r?$', text)}
    own = {k: str(v) for k, v in c['env'].items()}
    extra = lambda k: k.startswith('MKW_CAPTURE_') or k == 'MKW_FRONT_END'
    return all(extra(k) or own.get(k) == v for k, v in ran.items()) and all(extra(k) or k in ran for k in own)


def fragments():
    """Log text -> file, for text that appears in one source file only."""
    names = subprocess.run(['git', 'ls-files', 'runtime/src', 'runtime/include'], cwd=ROOT, capture_output=True, text=True, check=True).stdout.split()
    where = collections.defaultdict(set)
    for n in names:
        if not n.endswith(('.cpp', '.h')): continue
        for line in open(os.path.join(ROOT, n), encoding='utf-8', errors='replace'):
            if line.lstrip().startswith(('//', '#include')): continue
            for m in LITERAL.finditer(line):
                p = max(SPEC.split(m[1]), key=len).strip()
                # (one word is a switch, a picture's name or a key, not a sentence of the log)
                if len(p) >= MIN_FRAGMENT and ' ' in p: where[p].add(n)
    return {p: next(iter(f)) for p, f in where.items() if len(f) == 1}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--runs', default=os.path.join(os.environ.get('LOCALAPPDATA', ''), 'Programs', 'WiiCompiled', 'TestRuns'))
    ap.add_argument('--dry-run', action='store_true')
    a = ap.parse_args()
    data = json.load(open(MAP, encoding='utf-8'))
    table = case_table()
    logs = collections.defaultdict(list)
    for lg in glob.glob(os.path.join(a.runs, '*', '*', 'UserData', 'Logs', '*', 'console.log')):
        name = re.sub(r'-\d+$', '', lg.split(os.sep)[-5])
        m = re.search(r'_(\d+)_pid\d+$', os.path.dirname(lg))
        if name in table and m: logs[name].append((int(m[1]), lg))

    frag = fragments()
    reach = collections.defaultdict(set)
    old = {(r['file'], r['text']): set(data['sets'][r['set']]) for r in data.get('reach', [])}
    fresh = set()
    for name, c in table.items():
        entry = data['cases'].setdefault(name, {'feature': 'NOT DESCRIBED YET'})
        secs, text = [], ''
        for start, lg in sorted(logs[name], reverse=True):
            if len(secs) == KEEP: break
            t = open(lg, encoding='utf-8', errors='replace').read()
            if not as_defined(c, t) or not (entry.get('referenceOnly') or judge(c, t, os.path.dirname(lg))): continue
            # (a run's folder is stamped at the game's start; the check stops the game, then waits 2 s and tidies up)
            secs.append(os.path.getmtime(lg) - start + 3)
            text += '\n'.join(l for l in t.split('\n') if not l.startswith('[runtime] env:'))
        if not secs and 'secs' in entry: continue
        entry.update(settings(c, text))
        entry['secs'] = round(statistics.median(secs)) if secs else None
        entry['runs'] = len(secs)
        if secs:
            fresh.add(name)
            for p, f in frag.items():
                if p in text: reach[(f, p)].add(name)
    for k, cases in old.items():
        if frag.get(k[1]) == k[0]: reach[k] |= {x for x in cases if x in table and x not in fresh}
    for gone in [n for n in data['cases'] if n not in table]: del data['cases'][gone]
    data['cases'] = {n: data['cases'][n] for n in table}
    # (many lines were printed by the same cases: each set of cases is written once and named)
    sets, rows = {}, []
    for (f, p), c in sorted(reach.items()):
        if c: rows.append({'file': f, 'text': p, 'set': sets.setdefault(tuple(n for n in table if n in c), f's{len(sets) + 1}')})
    data.pop('reach', None)
    data['sets'] = {name: list(c) for c, name in sets.items()}
    data['reach'] = rows

    unknown = [n for n, c in data['cases'].items() if c.get('secs') is None]
    print(f"{len(table)} cases, {len(fresh)} measured now, {len(data['reach'])} log lines in {len({r['file'] for r in data['reach']})} files; "
          f"no duration: {', '.join(unknown) or 'none'}; full set {sum(c['secs'] or 0 for c in data['cases'].values()) / 60:.0f} case-minutes")
    if not a.dry_run:
        with open(MAP, 'w', encoding='utf-8', newline='\n') as f: f.write(dump(data))


def dump(d):
    """JSON with one case, rule or log line per line, so changes read well in a diff."""
    one = lambda x: json.dumps(x, ensure_ascii=False)
    parts = []
    for k, v in d.items():
        if k in ('cases', 'sets'): body = '{\n' + ',\n'.join(f'    {one(n)}: {one(c)}' for n, c in v.items()) + '\n  }'
        elif k in ('rules', 'reach'): body = '[\n' + ',\n'.join(f'    {one(r)}' for r in v) + '\n  ]'
        else: body = one(v)
        parts.append(f'  {one(k)}: {body}')
    return '{\n' + ',\n'.join(parts) + '\n}\n'


if __name__ == '__main__':
    sys.exit(main())
