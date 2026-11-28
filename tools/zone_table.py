"""Compile IANA zone offsets for TZID feeds that omit VTIMEZONE."""
import json
from datetime import datetime, timezone
from zoneinfo import ZoneInfo,available_timezones
from pathlib import Path
start=int(datetime(2000,1,1,tzinfo=timezone.utc).timestamp())
end=int(datetime(2052,1,1,tzinfo=timezone.utc).timestamp())
zones={}; tables=[]; seen={}
for name in sorted(available_timezones()):
    if name.startswith(('posix/','right/','SystemV/')) or name in ('localtime','Factory'):continue
    z=ZoneInfo(name)
    def offset(t):return int(datetime.fromtimestamp(t,z).utcoffset().total_seconds())
    last=offset(start); row=[start,last]
    for t in range(start+7*86400,end,7*86400):
        nxt=offset(t)
        if nxt==last:continue
        lo=t-7*86400;hi=t
        while hi-lo>1:
            mid=(lo+hi)//2
            if offset(mid)==last:lo=mid
            else:hi=mid
        row.extend([hi,nxt]);last=nxt
    key=tuple(row)
    if key not in seen:seen[key]=len(tables);tables.append(row)
    zones[name]=seen[key]
p=Path(__file__).resolve().parents[1]/'assets/ical/zones.json'
p.write_text(json.dumps([zones,tables],separators=(',',':')))
