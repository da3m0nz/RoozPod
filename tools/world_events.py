"""World events for the entertainment calendar: technology and games showcases,
festivals and award ceremonies, and major sports. Used by entertainment.py.

Two sources, best first:
  * Wikidata: dated editions of each event series (e.g. "2027 UEFA Champions
    League final"), found by the series' English name.
  * A rule for events that recur on a pattern (WWDC: the Monday of the second
    week of June). Such dates are marked as estimates until an edition with a
    real date appears on Wikidata, or a correction is added by hand.
Events announced only days ahead (State of Play, Nintendo Direct) cannot be
foreseen; add them to assets/entertainment-overrides.tsv.
"""
import datetime, urllib.parse

DEBUG = []   # what was found, published for checking

# category, title (original language; {y} is the year), Wikidata series name, rule, place (when always the same)
#   rule: (month, first day, weekday 0=Mon..6=Sun)  -> that weekday on or after the day
#         None                                       -> only from Wikidata (not yearly)
EVENTS = [
    # technology and games
    ('tech', 'CES {y}', 'Consumer Electronics Show', (1, 5, 1), 'لاس‌وگاس'),
    ('tech', 'MWC Barcelona {y}', 'Mobile World Congress', (2, 26, 0), 'بارسلون'),
    ('tech', 'Microsoft Build {y}', 'Microsoft Build', (5, 17, 0), 'سیاتل'),
    ('tech', 'Google I/O {y}', 'Google I/O', (5, 18, 1), 'مانتین‌ویو'),
    ('tech', 'Summer Game Fest {y}', 'Summer Game Fest', (6, 1, 4), 'لس‌آنجلس'),
    ('tech', 'Xbox Games Showcase {y}', None, (6, 3, 6), 'لس‌آنجلس'),
    ('tech', 'WWDC {y}', 'Worldwide Developers Conference', (6, 5, 0), 'کوپرتینو'),
    ('tech', 'Gamescom {y}', 'Gamescom', (8, 19, 2), 'کلن'),
    ('tech', 'Apple Event (iPhone) {y}', None, (9, 8, 1), 'کوپرتینو'),
    ('tech', 'Tokyo Game Show {y}', 'Tokyo Game Show', (9, 22, 3), 'توکیو'),
    ('tech', 'The Game Awards {y}', 'The Game Awards', (12, 7, 3), 'لس‌آنجلس'),
    ('tech', 'Samsung Galaxy Unpacked', 'Samsung Galaxy Unpacked', None, ''),
    ('tech', 'Tesla shareholder meeting', 'Tesla annual shareholder meeting', None, 'آستین'),
    # festivals and ceremonies
    ('show', 'Golden Globe Awards {y}', 'Golden Globe Awards', (1, 5, 6), 'بورلی‌هیلز'),
    ('show', 'Grammy Awards {y}', 'Grammy Awards', (2, 1, 6), 'لس‌آنجلس'),
    ('show', 'Academy Awards (Oscars) {y}', 'Academy Awards', (3, 8, 6), 'لس‌آنجلس'),
    ('show', 'Coachella {y}', 'Coachella Valley Music and Arts Festival', (4, 8, 4), 'ایندیو، کالیفرنیا'),
    ('show', 'Met Gala {y}', 'Met Gala', (5, 1, 0), 'نیویورک'),
    ('show', 'Cannes Film Festival {y}', 'Cannes Film Festival', (5, 11, 1), 'کن، فرانسه'),
    ('show', 'Eurovision Song Contest {y} (final)', 'Eurovision Song Contest', (5, 15, 5), ''),
    ('show', 'Glastonbury Festival {y}', 'Glastonbury Festival', (6, 22, 2), 'سامرست، انگلستان'),
    ('show', 'Tomorrowland {y}', 'Tomorrowland', (7, 17, 4), 'بوم، بلژیک'),
    ('show', 'Venice Film Festival {y}', 'Venice Film Festival', (8, 26, 2), 'ونیز'),
    # sports
    ('sport', 'Super Bowl {y}', 'Super Bowl', (2, 8, 6), ''),
    ('sport', 'UEFA Europa League Final {y}', None, (5, 17, 2), ''),
    ('sport', 'UEFA Champions League Final {y}', 'UEFA Champions League Final', (5, 27, 5), ''),
    ('sport', 'NBA Finals {y}', 'NBA Finals', (6, 2, 3), ''),
    ('sport', 'Wimbledon {y}', 'The Championships, Wimbledon', (6, 26, 0), 'لندن'),
    ('sport', 'Tour de France {y}', 'Tour de France', (7, 1, 5), 'فرانسه'),
    ('sport', 'FIFA World Cup', 'FIFA World Cup', None, ''),
    ('sport', 'UEFA European Championship', 'UEFA European Championship', None, ''),
    ('sport', 'Summer Olympic Games', 'Summer Olympic Games', None, ''),
    ('sport', 'Winter Olympic Games', 'Winter Olympic Games', None, ''),
    ('sport', 'Paralympic Games', 'Summer Paralympic Games', None, ''),
    ('sport', 'Asian Games', 'Asian Games', None, ''),
    ('sport', 'AFC Asian Cup', 'AFC Asian Cup', None, ''),
    ('sport', 'FIFA Women\'s World Cup', "FIFA Women's World Cup", None, ''),
    ('sport', 'FIFA Club World Cup', 'FIFA Club World Cup', None, ''),
    ('sport', 'Copa América', 'Copa América', None, ''),
    ('sport', 'Africa Cup of Nations', 'Africa Cup of Nations', None, ''),
    ('sport', 'Rugby World Cup', 'Rugby World Cup', None, ''),
    ('sport', 'Cricket World Cup', 'Cricket World Cup', None, ''),
    ('sport', 'World Athletics Championships', 'World Athletics Championships', None, ''),
]

def estimate(rule, year):
    month, day, weekday = rule
    d = datetime.date(year, month, day)
    return d + datetime.timedelta(days=(weekday - d.weekday()) % 7)

def world_events(fetch, Release, start, end, log=print):
    """Releases for the tech, show and sport categories between start and end."""
    # 1. Each series' Wikidata item, by its English name.
    series = {}
    for cat, title, name, rule, place in EVENTS:
        if not name: continue
        try:
            r = fetch('https://www.wikidata.org/w/api.php?' + urllib.parse.urlencode(
                {'action': 'wbsearchentities', 'search': name, 'language': 'en', 'type': 'item', 'limit': 7, 'format': 'json'}))
            # Only the series itself: its name or an alias matches exactly (not "2018 Asian Games").
            exact = [x for x in r.get('search', []) if x.get('match', {}).get('text', '').lower() == name.lower()]
            if exact: series[exact[0]['id']] = (cat, title, name, rule, place)
            DEBUG.append(f"search {name}: {[(x['id'], x.get('label'), x.get('description')) for x in r.get('search', [])]}")
        except Exception as e:
            log('wikidata search', name, e); DEBUG.append(f'search {name}: {e!r}')
    # 2. Their editions with a day-precise start (or point in time) and an optional end.
    found = []
    if series:
        values = ' '.join('wd:' + q for q in series)
        # Editions name their series in one of these; the same form as the queries for works.
        queries = [f'''SELECT ?series ?item ?label ?start ?end ?city ?country ?countryEn ?cityEn WHERE {{
  VALUES ?series {{ {values} }}
  ?item wdt:P31|wdt:P179|wdt:P361|wdt:P3450 ?series.
  ?item p:{prop} ?st. ?st psv:{prop} [wikibase:timeValue ?start; wikibase:timePrecision 11].
  FILTER(?start >= "{start.isoformat()}T00:00:00Z"^^xsd:dateTime && ?start <= "{end.isoformat()}T00:00:00Z"^^xsd:dateTime)
  OPTIONAL {{ ?item p:P582 ?e. ?e psv:P582 [wikibase:timeValue ?end; wikibase:timePrecision 11]. }}
  ?item rdfs:label ?label FILTER(lang(?label)="en")
  OPTIONAL {{ ?item wdt:P276 ?where. ?where rdfs:label ?city FILTER(lang(?city)="fa") }}
  OPTIONAL {{ ?item wdt:P17 ?land. ?land rdfs:label ?country FILTER(lang(?country)="fa") }}
  OPTIONAL {{ ?item wdt:P17 ?land2. ?land2 rdfs:label ?countryEn FILTER(lang(?countryEn)="en") }}
  OPTIONAL {{ ?item wdt:P276 ?where2. ?where2 rdfs:label ?cityEn FILTER(lang(?cityEn)="en") }}
}}''' for prop in ('P580', 'P585')]
        try:
            rows = []
            for query in queries:
                r = fetch('https://query.wikidata.org/sparql?' + urllib.parse.urlencode({'query': query, 'format': 'json'}))
                rows += r['results']['bindings']
            DEBUG.append(f"sparql rows: {len(rows)}")
            # One edition can come back in several rows (one per place or label); merge them.
            # A single venue or city names the place; a tournament in several cities names its country.
            places, venues = {}, {}
            for b in rows:
                qid = b['item']['value'].rsplit('/', 1)[1]
                if 'cityEn' in b: venues.setdefault(qid, set()).add(b['cityEn']['value'])
            for b in rows:
                qid = b['item']['value'].rsplit('/', 1)[1]
                order = (('country', 0), ('countryEn', 1), ('city', 2), ('cityEn', 3)) if len(venues.get(qid, ())) > 1 else \
                        (('city', 0), ('country', 1), ('cityEn', 2), ('countryEn', 3))
                for k, rank in order:
                    if k in b and (qid not in places or places[qid][0] > rank): places[qid] = (rank, b[k]['value'])
            seen = set()
            for b in rows:
                qid = b['item']['value'].rsplit('/', 1)[1]
                if qid in seen: continue
                seen.add(qid)
                cat, title, name, rule, place = series[b['series']['value'].rsplit('/', 1)[1]]
                first = datetime.date.fromisoformat(b['start']['value'][:10])
                last = datetime.date.fromisoformat(b['end']['value'][:10]) if 'end' in b else None
                # The usual city when the event always meets there; otherwise Wikidata's place, Persian first.
                where = place or places.get(qid, (0, ''))[1]
                found.append((cat, name, qid, b['label']['value'], first, last, where))
                DEBUG.append(f"edition {name}: {qid} {b['label']['value']} {first} {last} place={where!r}")
        except Exception as e:
            log('wikidata events', repr(e)); DEBUG.append(f'sparql: {e!r}')
    out = []
    confirmed = set()
    for cat, name, qid, label, first, last, where in found:
        confirmed.add((name, first.year))
        if last and last > first:
            r = Release('wd:' + qid, cat, first, label, where, 50);r.phase = 4;out.append(r)   # 4: the first day
            if start <= last <= end:
                r = Release('wd:' + qid + ':end', cat, last, label, where, 50);r.phase = 8;out.append(r)   # 8: the last day
        else:
            out.append(Release('wd:' + qid, cat, first, label, where, 50))
    # 3. Estimates for yearly events without a confirmed edition that year.
    for cat, title, name, rule, place in EVENTS:
        if not rule: continue
        for year in range(start.year, end.year + 1):
            if name and (name, year) in confirmed: continue
            day = estimate(rule, year)
            if start <= day <= end:
                r = Release(f'rule:{title.split(" {")[0]}:{year}', cat, day, title.format(y=year), place, 10)
                r.estimated = True
                out.append(r)
    return out
