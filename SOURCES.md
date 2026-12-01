# منابع رویدادهای روزپاد

| دسته | مبنا |
|---|---|
| رویدادهای شخصی | نشانی‌های اشتراک iCalendar که صاحب دستگاه در تنظیمات وارد می‌کند. [راهنمای Google Calendar](https://support.google.com/calendar/answer/37648) · [استاندارد iCalendar](https://www.rfc-editor.org/rfc/rfc5545) |
| رویدادهای تقویم رسمی ایران | دادهٔ [Persian Calendar](https://github.com/persian-calendar/events) برگرفته از [تقویم رسمی سال ۱۴۰۵ دانشگاه تهران](https://calendar.ut.ac.ir/documents/2139738/7092644/Calendar-1405.pdf) |
| رویدادهای ایران باستان | بخش AncientIran در همان مجموعه، با ارجاع به [StarCalendar](https://github.com/ilius/starcal) |
| رویدادهای بین‌المللی | فهرست [سازمان ملل](https://www.un.org/en/observances/list-days-weeks)، دادهٔ Persian Calendar و تاریخ جشن‌های فرهنگی در [Time and Date](https://www.timeanddate.com/holidays/). تاریخ و نشانی مرجع تک‌تک موارد افزوده در [فهرست داده](assets/cultural-events.json) موجود است. |
| رویدادهای شیعی | رویدادهای مرتبط با اهل‌بیت و آیین‌های شیعی از دادهٔ تقویم ایران، با جدول ماه قمری ایران |
| اصناف و مشاغل | روزهای حرفه‌ای ثبت‌شده در همان داده، از جمله روز معلم، پزشک، پرستار، مهندسی، خبرنگار و حسابدار |

[Time.ir](https://www.time.ir/) و [Taghvim.com](https://www.taghvim.com/) برای مقایسهٔ دستی تاریخ و رویدادهای روز در دسترس‌اند. داده‌های عمومی همراه بستهٔ برنامه منتشر می‌شوند.

برگردان ماه‌های شمسی مطابق نام‌های رایج دری افغانستان و دادهٔ [Unicode CLDR](https://www.unicode.org/cldr/cldr-aux/charts/24/summary/fa_AF.html) است. برای تاریخ‌های زمان‌دار از VTIMEZONE داخل اشتراک استفاده می‌شود. در صورت فقدان آن، جدول منطقه‌های زمانی IANA برای سال‌های ۲۰۰۰ تا ۲۰۵۱ همراه برنامه است.

## آسمان و اوقات شرعی

- موقعیت ماه، خورشید و لحظهٔ اعتدال‌ها و انقلاب‌ها با الگوریتم‌های کتاب «Astronomical Algorithms» نوشتهٔ ژان میوس (فصل‌های ۲۵، ۲۷ و ۴۷) محاسبه می‌شوند. برج‌ها استوایی (حمل از اعتدال بهاری) هستند، مانند تقویم‌های ایرانی.
- اوقات شرعی با الگوریتم [PrayTimes](http://praytimes.org) محاسبه می‌شوند. روش پیش‌فرض، روش مؤسسهٔ ژئوفیزیک دانشگاه تهران است (صبح ۱۷٫۷°، مغرب ۴٫۵°، عشا ۱۴°). مختصات شهرها از [GeoNames](https://www.geonames.org) (CC BY 4.0) گرفته شده است.

## آب‌وهوا

- **[Open-Meteo](https://open-meteo.com)**: دمای اکنون و پیش‌بینی سه روز برای شهر انتخاب‌شده. داده‌ها با مجوز [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)؛ فقط مختصات شهر فرستاده می‌شود و در تنظیمات قابل خاموش کردن است.

## دنیای سرگرمی

تاریخ انتشار بازی‌ها، فیلم‌ها، سریال‌ها و آلبوم‌ها، و رویدادهای فناوری، جشنواره‌ها و مسابقات ورزشی هر روز با `tools/entertainment.py` (در `.github/workflows/entertainment.yml`) جمع‌آوری و روی شاخهٔ `data` همین مخزن منتشر می‌شود. روزپاد آن را فقط وقتی دریافت می‌کند که یکی از دسته‌ها در «تنظیمات ← دنیای سرگرمی» روشن باشد.

- **[TMDB](https://www.themoviedb.org)**: فیلم‌ها و آغاز فصل‌های سریال. This product uses the TMDB API but is not endorsed or certified by TMDB.
- **[IGDB](https://www.igdb.com)**: بازی‌های ویدیویی. Data provided by IGDB.com.
- **[Wikidata](https://www.wikidata.org)** (CC0): تاریخ رویدادها، و جایگزین دسته‌های دیگر وقتی منبع اصلی در دسترس نیست.
- **[ویکی‌پدیا](https://en.wikipedia.org)** (CC BY-SA): فهرست آلبوم‌های هر سال.

رویدادهای سالانه‌ای که هنوز اعلام نشده‌اند از الگوی همیشگی‌شان تخمین زده و با «تاریخ تقریبی» مشخص می‌شوند (فهرست در `tools/world_events.py`).

نام آثار به زبان اصلی است. اصلاح دستی: `assets/entertainment-overrides.tsv`.
