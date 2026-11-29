"""Build immutable native tables from the vendored Persian Calendar data."""
import json
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
assets = root / "assets"
leaps = (assets / "LookupTableConverter.kt").read_text(encoding='utf-8').split("1304, 1309,")[1].split(")")[0]
leaps = {1304, 1309, *map(int, re.findall(r"\d+", leaps))}
lunar = re.findall(r"/\*(\d+)\*/ 0b([01_]+)", (assets / "IranianIslamicDateConverter.kt").read_text(encoding='utf-8'))
tables = []
for name, first, lengths in [
    ("solar", 2424231, (31 if m <= 6 else 30 if m < 12 or y in leaps else 29 for y in range(1304, 1499) for m in range(1, 13))),
    ("lunar", 2396005, (29 + int(bit) for _, bits in lunar for bit in bits.replace("_", ""))),
]:
    starts = [first]
    for days in lengths:
        starts.append(starts[-1] + days)
    tables.append("static const int " + name + "[] = {" + ",".join(map(str, starts)) + "};")
rules = ["simple", "single event", "end of month", "nth weekday of month", "last weekday of month", "nth day from", "easter"]
# Category is independent of the official holiday flag.
job_titles = ("پزشک","پرستار","مهندسی","مشاغل","خبرنگار","معلم","کارمند","داروساز","روان‌شناس","کارشناس","آزمایشگاهیان","معمار","کارگر","صنعت ","بهورز","بهوَرز","رانندگان","مشاور املاک","اصناف","نقشه‌برداری","عینک‌سازی","روز خیاط","خلبان","کفاش","محیط‌بان","حسابدار","آرایشگر","قناد","ویراستار","بازاریاب","خادمان آرامستان","دفاتر اسناد رسمی","آتش‌نشانی","دندان","کتابدار","ماما")
shia_titles = ("حضرت امام","حضرت علی ","حضرت فاطمه","حضرت زهرا","حضرت زینب","حضرت ابوالفضل","حضرت معصومه","حضرت امیر","حضرت قائم","تاسوعا","عاشورا","اربعین حسینی","شب قدر","حضرت ولی عصر","نقی الهادی","غدیر","دههٔ امامت","مباهله","حضرت ام‌البنین","صحیفهٔ سجادیه","نهج‌البلاغه","حضرت عبدالعظیم","شاهچراغ","امامزاده")
cultural = json.loads((assets/"cultural-events.json").read_text(encoding='utf-8'))
# Replaced by entries in cultural-events.json or us-events.json (Black Friday follows Thanksgiving).
aliases = {"آغاز سال میلادی","ولادت حضرت عیسی مسیح (ع)","جشن هالووین","جمعهٔ سیاه یا بلک فرایدی (آخرین جمعهٔ نوامبر)"}
events = []
catalog = json.loads((assets / "events.json").read_text(encoding='utf-8'))["data"]
catalog += [dict(type="International",calendar="Gregorian",rule="simple",month=m,day=d,title=t,holiday=False) for m,d,t,url in cultural]
american = json.loads((assets/"us-events.json").read_text(encoding='utf-8'))["data"]
catalog += [dict(e,type="International",calendar="Gregorian",holiday=False) for e in american]
# Titles changed for clarity: Iran's Mother's Day is Fatima's birthday.
renamed = {
    "ولادت حضرت فاطمهٔ زهرا (س) (سال هشتم قبل از هجرت) و روز زن": "ولادت حضرت فاطمهٔ زهرا (س)، روز زن و روز مادر",
}
# The same occasion listed twice in one category: one combined event.
merged = {
    "تشکیل بسیج مستضعفان به فرمان حضرت امام خمینی (ره) (۱۳۵۸ ه‍.ش)": "روز بسیج مستضعفان، سالروز تشکیل بسیج به فرمان امام خمینی (ره) (۱۳۵۸ ه‍.ش)",
    "روز بسیج مستضعفان": None,
    "تصویب قانون اساسی جمهوری اسلامی ایران (۱۳۵۸ ه‍.ش)": "روز قانون اساسی جمهوری اسلامی ایران (تصویب در ۱۳۵۸ ه‍.ش)",
    "روز قانون اساسی جمهوری اسلامی ایران": None,
    "سالروز ازدواج حضرت امام علی (ع) و حضرت فاطمه (س) (۲ ه‍.ق)": "روز ازدواج، سالروز ازدواج حضرت امام علی (ع) و حضرت فاطمه (س) (۲ ه‍.ق)",
    "روز ازدواج": None,
}
# The same occasion in two categories: the second is hidden on a day the first is shown.
duplicate_of = {
    "جشن نوروز، نوروز جمشیدی (جمشید پیشدادی) - ابتدای بهار": "آغاز نوروز",
    "نوروز بزرگ (هودرو)، زادروز آشو زرتشت - روییدن مشی و مشیانه": "زادروز زرتشت پیامبر",
    "بزرگداشت استاد توس فردوسی بزرگ": "روز پاسداشت زبان فارسی و بزرگداشت حکیم ابوالقاسم فردوسی",
    "جشن شب یلدا": "شب یلدا (چله)",
}
rows = []
for e in catalog:
    if e["type"] not in ("Iran", "AncientIran", "International"):
        continue
    if e["title"] in aliases: continue
    if e["title"] in merged:
        if merged[e["title"]] is None: continue
        e = dict(e, title=merged[e["title"]])
    official = e["title"] in renamed
    e = dict(e, title=renamed.get(e["title"], e["title"]))
    e = dict(e, title=e["title"].replace("آفتاب", "خورشید"))   # one word for the Sun across the app
    group = {"Iran":1,"AncientIran":2,"International":3}[e["type"]]
    if group == 1 and any(k in e["title"] for k in job_titles): group=5
    if group == 1 and any(k in e["title"] for k in shia_titles) and "به روایت اهل سنت" not in e["title"] and not official: group=4
    if group == 1 and e["calendar"]=="Gregorian" and "جهانی" in e["title"]: group=3
    if e["title"].startswith("ولادت حضرت زینب") and "روز پرستار" in e["title"]:
        e=dict(e,title=e["title"].split(" و روز پرستار")[0]); group=4
        rows.append(([2,5,0,0,5,5,0,0,0,0], "روز پرستار"))
    fields = [["Persian","Gregorian","Hijri"].index(e["calendar"]), group, rules.index(e["rule"]), *(e.get(k, 0) for k in ("year","month","day","nth","weekday","offset")), int(e["holiday"])]
    rows.append((fields, e["title"]))
index = {title: i for i, (_, title) in enumerate(rows)}
missing = [t for t in duplicate_of.values() if t not in index] + [t for t in duplicate_of if t not in index]
if missing: raise SystemExit("duplicate_of refers to unknown titles: " + ", ".join(missing))
for fields, title in rows:
    primary = index[duplicate_of[title]] if title in duplicate_of else -1
    events.append("{" + ",".join(map(str, fields + [primary])) + "," + json.dumps(title, ensure_ascii=False) + "}")
tables.append("static const Event events[] = {\n" + ",\n".join(events) + "\n};")
(root / "src/tables.h").write_text("\n".join(tables) + "\n", encoding="utf-8")
