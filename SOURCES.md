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

## Entertainment calendar

Release dates of video games, films, TV series and albums are gathered daily by
`tools/entertainment.py` (`.github/workflows/entertainment.yml`) and published on
the repository's `data` branch, which RoozPod downloads only when a category is
turned on in Settings → تقویم سرگرمی.

- **TMDB** — films and TV season premieres. This product uses the TMDB API but is
  not endorsed or certified by TMDB. https://www.themoviedb.org
- **IGDB** — video games. Data provided by IGDB.com. https://www.igdb.com
- **Wikidata** — albums, and a fallback for the other categories. CC0. https://www.wikidata.org

Titles are kept in their original language. Corrections: `assets/entertainment-overrides.tsv`.
