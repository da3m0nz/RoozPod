"""Build immutable native tables from the vendored Persian Calendar data."""
import json
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
assets = root / "assets"
leaps = (assets / "LookupTableConverter.kt").read_text().split("1304, 1309,")[1].split(")")[0]
leaps = {1304, 1309, *map(int, re.findall(r"\d+", leaps))}
lunar = re.findall(r"/\*(\d+)\*/ 0b([01_]+)", (assets / "IranianIslamicDateConverter.kt").read_text())
tables = []
for name, first, lengths in [
    ("solar", 2424231, (31 if m <= 6 else 30 if m < 12 or y in leaps else 29 for y in range(1304, 1499) for m in range(1, 13))),
    ("lunar", 2396005, (29 + int(bit) for _, bits in lunar for bit in bits.replace("_", ""))),
]:
    starts = [first]
    for days in lengths:
        starts.append(starts[-1] + days)
    tables.append("static const int " + name + "[] = {" + ",".join(map(str, starts)) + "};")
rules = ["simple", "single event", "end of month", "nth weekday of month", "last weekday of month", "nth day from"]
events = []
for e in json.loads((assets / "events.json").read_text())["data"]:
    if e["type"] not in ("Iran", "AncientIran", "International"):
        continue
    fields = [["Persian","Gregorian","Hijri"].index(e["calendar"]), ["Iran","AncientIran","International"].index(e["type"]), rules.index(e["rule"]), *(e.get(k, 0) for k in ("year","month","day","nth","weekday","offset")), int(e["holiday"])]
    events.append("{" + ",".join(map(str,fields)) + "," + json.dumps(e["title"],ensure_ascii=False) + "}")
tables.append("static const Event events[] = {\n" + ",\n".join(events) + "\n};")
(root / "src/tables.h").write_text("\n".join(tables) + "\n")
