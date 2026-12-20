"""Update the calendar data from Persian Calendar: python tools/update_data.py [--write]

Fetches the latest events (official Iranian calendar, ancient Iranian and
international days) and the official Iranian lunar month table, compares them
with assets/, and prints what changed. With --write it replaces the files,
regenerates src/tables.h and runs the calendar tests.

Every year, when the University of Tehran publishes the next official
calendar and Persian Calendar adds it, run this script (or let the "Data
update" workflow open a pull request). See docs/MAINTENANCE.md."""
import collections, json, subprocess, sys, urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / 'assets'
EVENTS = 'https://raw.githubusercontent.com/persian-calendar/events/main/events.json'
CALENDAR_RAW = 'https://raw.githubusercontent.com/persian-calendar/calendar/main/src/commonMain/kotlin/io/github/persiancalendar/calendar/'
TABLES = {'IranianIslamicDateConverter.kt': 'islamic/', 'LookupTableConverter.kt': 'persian/'}

def fetch(url):
    req = urllib.request.Request(url, headers={'User-Agent': 'RoozPod data update'})
    with urllib.request.urlopen(req, timeout=60) as r:
        return r.read()

STOP = set('روز جشن شب جهانی بین‌المللی ملی و از در به با برای ها های سالروز آغاز هفته (س) (ع) (ص) حضرت ایران'.split())
def same_day_pairs(data):
    """Events on the same date whose titles share a significant word: possible duplicates."""
    import re
    def words(t):
        t = re.sub(r'\([^)]*\)', ' ', t)
        return {w for w in re.findall(r'[\u0600-\u06FF\u200c]+', t) if w not in STOP and len(w) > 2}
    groups = collections.defaultdict(list)
    for e in data['data']:
        if e['type'] in ('Iran', 'AncientIran', 'International'):
            groups[(e['calendar'], e.get('rule'), e.get('month'), e.get('day'), e.get('nth'), e.get('weekday'))].append(e['title'])
    pairs = set()
    for titles in groups.values():
        for i, a in enumerate(titles):
            for b in titles[i + 1:]:
                if words(a) & words(b):
                    pairs.add(tuple(sorted((a, b))))
    return pairs

def summary(data):
    """Holiday counts per year, titles per type, and the Iran source."""
    events = data['data']
    titles = collections.defaultdict(set)
    for e in events:
        titles[e['type']].add(e['title'])
    holidays = collections.Counter(e['calendar'] for e in events if e['type'] == 'Iran' and e.get('holiday'))
    return data.get('Source', {}).get('Iran', ''), titles, holidays

def main():
    write = '--write' in sys.argv
    changed = []
    new_events = fetch(EVENTS)
    old = json.loads((ASSETS / 'events.json').read_text(encoding='utf-8'))
    new = json.loads(new_events)
    old_src, old_titles, old_h = summary(old)
    new_src, new_titles, new_h = summary(new)
    if new != old:
        changed.append('events.json')
        print('## Events')
        if old_src != new_src:
            print(f'- Official Iran source: {old_src} -> {new_src}')
        print(f'- Iranian holidays by calendar: {dict(old_h)} -> {dict(new_h)}')
        for kind in ('Iran', 'AncientIran', 'International'):
            added, removed = new_titles[kind] - old_titles[kind], old_titles[kind] - new_titles[kind]
            for t in sorted(added):
                print(f'- added ({kind}): {t}')
            for t in sorted(removed):
                print(f'- removed ({kind}): {t}')
        # A second look for the reviewer: same-day titles that may describe one occasion.
        for a, b in sorted(same_day_pairs(new) - same_day_pairs(old)):
            print(f'- possible duplicate: {a} | {b} (merge in tools/generate.py if they are the same)')
    tables = {}
    for name, folder in TABLES.items():
        tables[name] = fetch(CALENDAR_RAW + folder + name)
        if tables[name] != (ASSETS / name).read_bytes():
            changed.append(name)
            print(f'## {name} changed (lunar months or leap years)')
    if not changed:
        print('The data is up to date.')
        return
    if not write:
        print('\nRun with --write to apply these changes.')
        return
    (ASSETS / 'events.json').write_bytes(new_events)
    for name, body in tables.items():
        (ASSETS / name).write_bytes(body)
    subprocess.run([sys.executable, 'tools/generate.py'], cwd=ROOT, check=True)
    # RoozPod 2's engine (core/src/tables.rs) is made from the same tables
    subprocess.run([sys.executable, 'tools/tables_rs.py'], cwd=ROOT, check=True)
    build = ROOT / 'build'
    build.mkdir(exist_ok=True)
    subprocess.run(['cc', '-O2', 'src/core.cpp', 'tests/core.c', '-o', str(build / 'check'), '-lstdc++', '-lm'], cwd=ROOT, check=True)
    subprocess.run([str(build / 'check')], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    print('\nUpdated ' + ', '.join(changed) + '; src/tables.h and core/src/tables.rs regenerated and the calendar tests pass.')
    if old_src != new_src:
        print('Also update the year of the official calendar in SOURCES.md and README.md.')

if __name__ == '__main__':
    main()
