"""Build the entertainment calendar: python tools/entertainment.py [--history FILE] [--out DIR]

Collects release dates for the coming year from
  * TMDB  - films (theatrical and streaming premieres) and TV season premieres
  * IGDB  - video games
  * Wikidata - albums, and anything whose keyed source is unavailable
and writes DIR/entertainment.tsv, which RoozPod downloads, and DIR/history.tsv,
which remembers earlier dates so postponed releases can be marked.

Keys come from the environment and never reach the app:
  TMDB_TOKEN                               TMDB "API Read Access Token"
  TWITCH_CLIENT_ID, TWITCH_CLIENT_SECRET   IGDB, through a Twitch application
Without them those sources are skipped and Wikidata stands in.

Corrections live in assets/entertainment-overrides.tsv (see that file).

Output, UTF-8, one release a line after the header:
  YYYY-MM-DD <tab> category (game|film|series|music) <tab> postponed (0|1) <tab> title <tab> detail
"""
import argparse, datetime, json, os, re, sys, time, unicodedata, urllib.parse, urllib.request
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
AGENT = 'RoozPod-data/1.0 (https://github.com/da3m0nz/RoozPod)'
# The most anticipated releases of each month, per category.
PER_MONTH = {'game': 12, 'film': 10, 'series': 12, 'music': 8}
# Below these scores a release is too little known (TMDB popularity, IGDB hypes).
MIN_SCORE = {'film': 3, 'series': 15, 'game': 12, 'music': 0}
WIKI_SAMPLE = []   # the start of each album list page, published for checking the parser
FA_DIGITS = str.maketrans('0123456789', '۰۱۲۳۴۵۶۷۸۹')

def log(*a): print(*a, file=sys.stderr, flush=True)

def fetch(url, data=None, headers=None, tries=4):
    headers = {'User-Agent': AGENT, 'Accept': 'application/json', **(headers or {})}
    for attempt in range(tries):
        try:
            req = urllib.request.Request(url, data=data, headers=headers, method='POST' if data is not None else 'GET')
            with urllib.request.urlopen(req, timeout=60) as r:
                return json.loads(r.read().decode('utf-8'))
        except urllib.error.HTTPError as e:
            if e.code in (429, 500, 502, 503, 504) and attempt + 1 < tries:
                time.sleep(2 ** attempt * 3); continue
            raise
        except (urllib.error.URLError, TimeoutError):
            if attempt + 1 < tries: time.sleep(2 ** attempt * 3); continue
            raise

def norm(title):
    """Key for spotting the same work under slightly different titles."""
    t = unicodedata.normalize('NFKD', title).encode('ascii', 'ignore').decode().lower()
    return re.sub(r'[^a-z0-9]+', '', t)

class Release:
    def __init__(self, key, cat, date, title, detail='', score=0.0):
        self.key, self.cat, self.date, self.title, self.detail, self.score = key, cat, date, title.strip(), detail, score
        self.postponed = False
        self.estimated = False   # a yearly event's date from its usual pattern, not yet announced
        self.phase = 0           # an event over several days: 4 its first day, 8 its last

# ---------- TMDB ----------
def tmdb(path, **params):
    url = 'https://api.themoviedb.org/3' + path + '?' + urllib.parse.urlencode(params)
    return fetch(url, headers={'Authorization': 'Bearer ' + os.environ['TMDB_TOKEN']})

def tmdb_films(start, end):
    """Films opening in US cinemas (wide or limited), dated by that release."""
    out = []
    for page in range(1, 16):
        r = tmdb('/discover/movie', **{'region': 'US', 'with_release_type': '2|3', 'release_date.gte': start.isoformat(),
                 'release_date.lte': end.isoformat(), 'without_genres': '10770', 'sort_by': 'popularity.desc',
                 'include_adult': 'false', 'include_video': 'false', 'page': page})
        for m in r.get('results', []):
            if m.get('release_date') and m.get('title'):
                out.append(Release(f"tmdb:film:{m['id']}", 'film', datetime.date.fromisoformat(m['release_date']), m['title'], '', m.get('popularity', 0)))
        if page >= r.get('total_pages', 0): break
    return out

def tmdb_us_date(release):
    """The US cinema date of a chosen film (the discover list gives the first date anywhere)."""
    movie = release.key.rsplit(':', 1)[1]
    for country in tmdb(f'/movie/{movie}/release_dates').get('results', []):
        if country.get('iso_3166_1') != 'US': continue
        days = sorted(d['release_date'][:10] for d in country.get('release_dates', []) if d.get('type') in (2, 3) and d.get('release_date'))
        if days: return datetime.date.fromisoformat(days[0])
    return release.date

def tmdb_series(start, end):
    """Premieres of new seasons (and new shows) among the most popular series."""
    shows = []
    for page in range(1, 21):
        r = tmdb('/discover/tv', **{'air_date.gte': start.isoformat(), 'air_date.lte': end.isoformat(),
                 'without_genres': '10762|10763|10764|10766|10767', 'with_original_language': 'en|ko|ja|es', 'sort_by': 'popularity.desc', 'include_adult': 'false', 'page': page})
        shows += r.get('results', [])
        if page >= r.get('total_pages', 0): break
    out = []
    for s in shows:
        try: d = tmdb(f"/tv/{s['id']}")
        except Exception as e: log('tmdb tv', s['id'], e); continue
        ep = d.get('next_episode_to_air') or {}
        if ep.get('episode_number') != 1 or not ep.get('air_date'): continue
        day = datetime.date.fromisoformat(ep['air_date'])
        if not start <= day <= end: continue
        season = ep.get('season_number') or 1
        networks = [n['name'] for n in d.get('networks', [])][:1]
        detail = f'S{season:02d}'   # the season, as S05
        out.append(Release(f"tmdb:tv:{s['id']}:s{season}", 'series', day, d.get('name') or s.get('name'), detail, s.get('popularity', 0)))
    return out

# ---------- IGDB ----------
def igdb_games(start, end):
    token = fetch('https://id.twitch.tv/oauth2/token?' + urllib.parse.urlencode({
        'client_id': os.environ['TWITCH_CLIENT_ID'], 'client_secret': os.environ['TWITCH_CLIENT_SECRET'],
        'grant_type': 'client_credentials'}), data=b'')['access_token']
    headers = {'Client-ID': os.environ['TWITCH_CLIENT_ID'], 'Authorization': 'Bearer ' + token, 'Content-Type': 'text/plain'}
    a = int(datetime.datetime.combine(start, datetime.time(), datetime.timezone.utc).timestamp())
    b = int(datetime.datetime.combine(end, datetime.time(23, 59), datetime.timezone.utc).timestamp())
    out, offset = [], 0
    while offset < 2000:
        query = ('fields name,hypes,first_release_date,release_dates.date,release_dates.date_format,release_dates.category,'
                 'release_dates.platform.abbreviation;'
                 f' where release_dates.date >= {a} & release_dates.date <= {b} & hypes >= 8 & version_parent = null;'
                 f' sort hypes desc; limit 500; offset {offset};')
        games = fetch('https://api.igdb.com/v4/games', data=query.encode(), headers=headers)
        for g in games:
            exact = []
            for rd in g.get('release_dates', []):
                fmt = rd.get('date_format', rd.get('category'))   # 0: an exact day (newer field first)
                if fmt == 0 and rd.get('date') and a <= rd['date'] <= b: exact.append(rd)
            if not exact: continue
            first = min(rd['date'] for rd in exact)
            # Ports of games released earlier are left out.
            if g.get('first_release_date') and g['first_release_date'] < a: continue
            day = datetime.datetime.fromtimestamp(first, datetime.timezone.utc).date()
            platforms = []
            for rd in exact:
                p = (rd.get('platform') or {}).get('abbreviation')
                if rd['date'] == first and p and p not in platforms: platforms.append(p)
            out.append(Release(f"igdb:{g['id']}", 'game', day, g['name'], ' - '.join(platforms[:4]), g.get('hypes', 0)))
        if len(games) < 500: break
        offset += 500
    return out

# ---------- Wikidata ----------
WIKIDATA_TYPES = {
    'game': ('wd:Q7889', 'P577'),
    'film': ('wd:Q11424', 'P577'),
    'music': ('wd:Q482994 wd:Q208569', 'P577'),
    'series': ('wd:Q3464665', 'P580'),   # television season, by start time
}
def wikidata(cat, start, end):
    types, prop = WIKIDATA_TYPES[cat]
    extra = {'music': 'OPTIONAL { ?item wdt:P175 ?by. ?by rdfs:label ?detail FILTER(lang(?detail)="en") }',
             'series': 'OPTIONAL { ?item wdt:P179 ?show. ?show rdfs:label ?detail FILTER(lang(?detail)="en") }',
             'game': '', 'film': ''}[cat]
    query = f'''SELECT ?item ?label ?date ?links (SAMPLE(?detail) AS ?d) WHERE {{
  VALUES ?type {{ {types} }}
  ?item wdt:P31 ?type; p:{prop} ?st. ?st psv:{prop} [wikibase:timeValue ?date; wikibase:timePrecision 11].
  FILTER(?date >= "{start.isoformat()}T00:00:00Z"^^xsd:dateTime && ?date <= "{end.isoformat()}T00:00:00Z"^^xsd:dateTime)
  ?item wikibase:sitelinks ?links. FILTER(?links >= {5 if cat == 'film' else 3})
  FILTER NOT EXISTS {{ ?item wdt:{prop} ?earlier. FILTER(?earlier < "{start.isoformat()}T00:00:00Z"^^xsd:dateTime) }}
  ?item rdfs:label ?label FILTER(lang(?label)="en")
  {extra}
}} GROUP BY ?item ?label ?date ?links'''
    r = fetch('https://query.wikidata.org/sparql?' + urllib.parse.urlencode({'query': query, 'format': 'json'}))
    best = {}
    for b in r['results']['bindings']:
        qid = b['item']['value'].rsplit('/', 1)[1]
        day = datetime.date.fromisoformat(b['date']['value'][:10])
        title, detail = b['label']['value'], b.get('d', {}).get('value', '')
        if cat == 'series':
            # "Stranger Things season 5" -> the show's name with the season in Persian.
            m = re.search(r'season (\d+)', title, re.I)
            if detail and m: title, detail = detail, f'S{int(m.group(1)):02d}'
        rel = Release('wd:' + qid, cat, day, title, detail, float(b['links']['value']))
        # A work with several dates (festival premiere, regional releases): the earliest.
        if qid not in best or day < best[qid].date: best[qid] = rel
    return list(best.values())

# ---------- Wikipedia album lists ----------
MONTHS = {m: i for i, m in enumerate(['january', 'february', 'march', 'april', 'may', 'june', 'july', 'august',
                                      'september', 'october', 'november', 'december'], 1)}
def wiki_plain(text):
    text = re.sub(r'<ref[^>]*/>', '', text)
    text = re.sub(r'<ref[^>]*>.*?</ref>', '', text, flags=re.S)
    text = re.sub(r'<[^>]+>', '', text)
    for _ in range(3): text = re.sub(r'\{\{[^{}]*\}\}', '', text)
    text = re.sub(r'\[\[(?:[^|\]]*\|)?([^\]]*)\]\]', r'\1', text)
    text = re.sub(r"'{2,}", '', text)
    return re.sub(r'\s+', ' ', text).strip(' |')

def wikipedia_albums(start, end):
    """Wikipedia's "List of YYYY albums": notable albums, curated by editors.
    An album or artist with its own article ranks higher."""
    out = []
    def page(title):
        r = fetch('https://en.wikipedia.org/w/api.php?' + urllib.parse.urlencode(
            {'action': 'parse', 'page': title, 'prop': 'wikitext', 'format': 'json', 'formatversion': 2}))
        return r.get('parse', {}).get('wikitext', '')
    pages = []
    for year in sorted({start.year, end.year}):
        text = page(f'List of {year} albums')
        # A busy year is split into parts, e.g. "List of 2026 albums (January–June)".
        parts = re.findall(r'\[\[(List of %d albums \([^)\]]+\))\]\]' % year, text) if len(text) < 5000 else []
        pages += [(year, page(t)) for t in dict.fromkeys(parts)] or [(year, text)]
    for year, wikitext in pages:
        WIKI_SAMPLE.append(f'== {year} ({len(wikitext)} chars)\n' + wikitext[:3000])
        day, cells = None, []
        def flush():
            if day and len(cells) >= 2:
                artist, album = cells[0], cells[1]
                score = (2 if '[[' in album else 0) + (1 if '[[' in artist else 0)
                a, b = wiki_plain(artist), wiki_plain(album)
                if a and b and start <= day <= end:
                    out.append(Release('wp:' + norm(a) + ':' + norm(b), 'music', day, b, a, score))
        for line in wikitext.splitlines():
            line = line.strip()
            if line.startswith('|-') or line.startswith('|}'):
                flush(); cells = []; continue
            if line.startswith('!'):
                line = re.sub(r'<br\s*/?>', ' ', line, flags=re.I)
                m = re.search(r'\|\s*([A-Z][a-z]+)\s+(\d{1,2})\s*$', line) or re.search(r'!\s*([A-Z][a-z]+)\s+(\d{1,2})\s*$', line)
                if m and m.group(1).lower() in MONTHS:
                    try: day = datetime.date(year, MONTHS[m.group(1).lower()], int(m.group(2)))
                    except ValueError: day = None
                continue
            if line.startswith('|') and not line.startswith('|+'):
                cells += [c.strip() for c in line[1:].split('||')]
        flush()
    return out

# ---------- assembly ----------
def overrides():
    path = ROOT / 'assets/entertainment-overrides.tsv'
    rows = []
    if path.exists():
        for line in path.read_text(encoding='utf-8').splitlines():
            if not line.strip() or line.startswith('#'): continue
            cols = (line.split('\t') + ['', '', '', '', ''])[:5]
            rows.append([c.strip() for c in cols])
    return rows

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--history', default='')
    ap.add_argument('--out', default='build/entertainment')
    args = ap.parse_args()
    today = datetime.date.today()
    start, end = today - datetime.timedelta(days=7), today + datetime.timedelta(days=366)

    found, sources = defaultdict(list), []
    def collect(name, cat, fn):
        try:
            items = fn(start, end); found[cat] += items; sources.append(f'{name}:{cat}:{len(items)}'); log(name, cat, len(items)); return True
        except KeyError as e:
            log(name, cat, 'skipped, no', e); return False
        except Exception as e:
            log(name, cat, 'failed:', repr(e)); sources.append(f'{name}:{cat}:failed'); return False

    have_films = collect('tmdb', 'film', tmdb_films) if os.environ.get('TMDB_TOKEN') else False
    have_series = collect('tmdb', 'series', tmdb_series) if os.environ.get('TMDB_TOKEN') else False
    have_games = collect('igdb', 'game', igdb_games) if os.environ.get('TWITCH_CLIENT_ID') else False
    collect('wikipedia', 'music', wikipedia_albums)
    # Showcases, festivals and sports: two years ahead, as tournaments are fixed early.
    from world_events import world_events
    try:
        events = world_events(fetch, Release, start, today + datetime.timedelta(days=730), log)
        for r in events:
            if r.estimated and r.date > end: continue
            found[r.cat].append(r)
        sources.append(f'events:{len(events)}')
    except Exception as e:
        log('events failed:', repr(e)); sources.append('events:failed')
    for cat, covered in (('film', have_films), ('series', have_series), ('game', have_games), ('music', False)):
        if not covered: collect('wikidata', cat, lambda a, b, c=cat: wikidata(c, a, b))

    # One entry per work: the first source (TMDB, IGDB) wins over Wikidata.
    releases = []
    for cat, items in found.items():
        seen = {}
        for r in items:
            if r.key.split(':')[0] in ('tmdb', 'igdb') and r.score < MIN_SCORE.get(cat, 0): continue
            k = (cat, norm(r.title), r.detail if cat in ('series', 'tech', 'show', 'sport') else '')
            if k not in seen: seen[k] = r
        # The most anticipated of each month.
        by_month = defaultdict(list)
        for r in seen.values(): by_month[(r.date.year, r.date.month)].append(r)
        for month in by_month.values():
            month.sort(key=lambda r: -r.score); releases += month[:PER_MONTH.get(cat, 99)]

    for r in releases:
        if r.key.startswith('tmdb:film:'):
            try: r.date = tmdb_us_date(r)
            except Exception as e: log('tmdb date', r.key, e)
    releases = [r for r in releases if start <= r.date <= (end if r.cat in PER_MONTH else today + datetime.timedelta(days=730))]

    # Corrections: remove, date (move), add.
    for action, cat, date, title, detail in overrides():
        match = [r for r in releases if r.cat == cat and norm(r.title) == norm(title)]
        if action == 'place':   # the place (or other detail) of every entry of a release
            for r in match: r.detail = detail
            continue
        if detail and action != 'add':   # one entry: the first or last day of a tournament, or a given detail
            phase = {'آغاز': 4, 'روز پایانی': 8}.get(detail)
            match = [r for r in match if (r.phase == phase if phase else r.detail == detail)]
        if action == 'remove': releases = [r for r in releases if r not in match]
        elif action == 'date' and date:
            for r in match: r.date = datetime.date.fromisoformat(date)
        elif action == 'add' and date and not match:
            releases.append(Release('manual:' + norm(title), cat, datetime.date.fromisoformat(date), title, detail))
        elif action in ('date', 'add') and date:
            for r in match: r.date, r.estimated = datetime.date.fromisoformat(date), False   # a confirmed date replaces an estimate

    # Postponements: a later date than the one seen before.
    history = {}
    if args.history and Path(args.history).exists():
        for line in Path(args.history).read_text(encoding='utf-8').splitlines():
            parts = line.split('\t')
            if len(parts) >= 3: history[parts[0]] = (parts[1], parts[2] == '1')
    for r in releases:
        if r.estimated: continue   # an estimate moving is not a postponement
        before = history.get(r.key)
        if before:
            earlier, was = before
            # Later by more than two days (a day or two is often only a time zone).
            shift = (r.date - datetime.date.fromisoformat(earlier)).days
            r.postponed = shift > 2 or (was and shift >= 0)   # brought forward again: no longer marked
    for r in releases:
        if r.estimated: continue
        if r.key not in history or r.postponed != history[r.key][1] or abs((r.date - datetime.date.fromisoformat(history[r.key][0])).days) > 2:
            history[r.key] = (r.date.isoformat(), r.postponed)

    out = Path(args.out); out.mkdir(parents=True, exist_ok=True)
    releases.sort(key=lambda r: (r.date, r.cat, -r.score))
    clean = lambda s: re.sub(r'[\t\r\n]+', ' ', s).strip()
    lines = ['RoozPod entertainment 1', '# ' + today.isoformat() + ' ' + ' '.join(sources)]
    # Flags: 1 postponed, 2 estimated date, 4 first day of an event, 8 its last day.
    lines += [f'{r.date.isoformat()}\t{r.cat}\t{int(r.postponed) | (2 if r.estimated else 0) | r.phase}\t{clean(r.title)}\t{clean(r.detail)}' for r in releases]
    (out / 'entertainment.tsv').write_text('\n'.join(lines) + '\n', encoding='utf-8')
    import world_events
    (out / 'events-debug.txt').write_text('\n'.join(world_events.DEBUG), encoding='utf-8')
    (out / 'wiki-sample.txt').write_text('\n\n'.join(WIKI_SAMPLE), encoding='utf-8')
    (out / 'debug.tsv').write_text(''.join(f'{r.date}\t{r.cat}\t{r.score:.1f}\t{r.key}\t{clean(r.title)}\n' for r in releases), encoding='utf-8')
    (out / 'history.tsv').write_text(''.join(f'{k}\t{d}\t{int(p)}\n' for k, (d, p) in sorted(history.items())), encoding='utf-8')
    counts = defaultdict(int)
    for r in releases: counts[r.cat] += 1
    log('written:', dict(counts), 'postponed:', sum(r.postponed for r in releases))
    if not releases: sys.exit('no releases found')

if __name__ == '__main__':
    main()
