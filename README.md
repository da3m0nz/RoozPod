<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset=".github/brand/banner-dark.svg">
    <img src=".github/brand/banner-light.svg" alt="RoozPod · A Persian calendar with notes and reminders" width="100%">
  </picture>
</p>

<p align="center">
  <a href="https://github.com/da3m0nz/RoozPod/releases/latest"><img src=".github/brand/badge-download.svg" alt="Download the latest release" height="24"></a>
  <img src=".github/brand/badge-platforms.svg" alt="Platforms" height="24">
  <a href="https://github.com/da3m0nz"><img src=".github/brand/badge-yorha.svg" alt="Made by YoRHa Software" height="24"></a>
</p>

<p align="center">
  <a href="#screenshots"><b>Screenshots</b></a> &nbsp;·&nbsp;
  <a href="#download"><b>Download</b></a> &nbsp;·&nbsp;
  <a href="#features"><b>Features</b></a> &nbsp;·&nbsp;
  <a href="#build-from-source"><b>Build from source</b></a> &nbsp;·&nbsp;
  <a href="#contributors"><b>Contributors</b></a> &nbsp;·&nbsp;
  <a href="#فارسی"><b>فارسی</b></a>
</p>

**RoozPod** shows the day of the Persian month in the macOS menu bar or Windows taskbar. Open it to see holidays, compare Solar Hijri, Gregorian and lunar Hijri dates, or attach a reminder to a day.

## Screenshots

<table>
<tr>
<td width="50%" valign="top"><img src="docs/screenshots/month-light.png" alt="The Persian month, the selected day's events and prayer times in the large window" width="100%"><br><sub>Large window · Light</sub></td>
<td width="50%" valign="top"><img src="docs/screenshots/month-dark.png" alt="The same month in the dark theme" width="100%"><br><sub>Large window · Dark</sub></td>
</tr>
</table>

[The small window, opened from the taskbar or menu bar](docs/screenshots/small-dark.png)

## Download

| Platform | File | Installs to |
|---|---|---|
| Windows 10 and 11 (64-bit) | [`RoozPod-Windows-Setup.exe`](https://github.com/da3m0nz/RoozPod/releases/latest/download/RoozPod-Windows-Setup.exe) | `C:\Program Files\YoRHa Software\RoozPod` |
| macOS 12 or later (Apple Silicon and Intel) | [`RoozPod-macOS.pkg`](https://github.com/da3m0nz/RoozPod/releases/latest/download/RoozPod-macOS.pkg) | `/Applications/YoRHa Software/RoozPod.app` |

On Windows, the installer asks for administrator rights and installs RoozPod for every user of the computer; uninstall from Settings → Apps. Portable versions are also available: [Windows (zip)](https://github.com/da3m0nz/RoozPod/releases/latest/download/RoozPod-Windows-x64.zip) and [macOS (zip)](https://github.com/da3m0nz/RoozPod/releases/latest/download/RoozPod-macOS-Universal.zip). RoozPod tells you when a new version is out and can download it for you.

All versions are on the [Releases](https://github.com/da3m0nz/RoozPod/releases) page, each with a `SHA256SUMS.txt` file.

## Installation notice

YoRHa Software apps are free and open source. We don't buy code-signing certificates, so your operating system shows a warning the first time you run an installer. This is expected: every release is built by GitHub Actions straight from this repository.

### Windows
1. Run `RoozPod-Windows-Setup.exe`.
2. If **"Windows protected your PC"** appears, click **More info**.
3. Click **Run anyway**.
4. When Windows asks **"Do you want to allow this app to make changes to your device?"**, click **Yes**. The installer needs administrator rights to put the app in `C:\Program Files\YoRHa Software`.

### macOS
1. Open `RoozPod-macOS.pkg`.
2. If macOS says the installer **"cannot be opened"**, click **Done**.
3. Open **System Settings → Privacy & Security**.
4. Scroll down and click **Open Anyway** next to the installer's name.
5. Confirm with your password and continue the installation.

### Verify your download (optional)
Each release includes a `SHA256SUMS.txt` file. Compare it with:
- **Windows (PowerShell):** `Get-FileHash .\RoozPod-Windows-Setup.exe`
- **macOS / Linux:** `shasum -a 256 -c SHA256SUMS.txt --ignore-missing`

## Features

- **Check a day.** Press `Ctrl+Alt+R` on Windows or `Control+Option+R` on Mac. Choose a day to see events and copy a date.
- **Plan ahead.** Count working days, pin a note to the desktop or set a repeating reminder that works offline.
- **Connect calendars.** Subscribe to a read-only iCal feed, including Google Calendar. Keep the private calendar URL to yourself.

<details>
<summary>Calendar, events, notes and sync</summary>

- **Month calendar:** today in the colour of the season, holidays in red and a dot on days with reminders. The Gregorian or lunar Hijri day can be shown under each Persian date. Move between months with the buttons, the mouse wheel or Page Up / Page Down.
- **Day card:** the Persian, Gregorian and lunar Hijri dates, whether it's a holiday, and the day's events by category. Copy any date as text or numbers.
- **Hover card:** a summary of today when you rest the pointer on the icon.
- **Up next:** release dates of games, films, series and albums, and events such as WWDC, The Game Awards, the Oscars and the World Cup, week by week (off by default).
- **Notes:** coloured rich-text notes with links, each of which can also live on the desktop as a sticky note. Notes can belong to a day, and search finds them.
- **Sync:** keep reminders and notes in a folder you choose (for example iCloud Drive or OneDrive) to use them on more than one computer.

</details>

<details>
<summary>Tools, widgets, weather and clocks</summary>

- **More tools:** working days between two dates, a world clock, the Qibla direction, and "on this day" in history from Persian Wikipedia.
- **Widgets:** on the Mac, «Today», «Month» and «Prayer times» widgets in the widget gallery (right-click the desktop → Edit Widgets). On both systems, a small glass month calendar, a today card and a prayer-times card on the desktop, each with the weather. Drag to move; double-click to open the calendar.
- **Weather:** the current temperature, the next 24 hours, a 16-day forecast, air quality (from the nearest station, by WAQI, aqicn.org) and a heads-up before rain, snow or a storm, from [Open-Meteo](https://open-meteo.com), in the day card, hover card and widgets. Only your city's coordinates are sent, and you can turn it off.
- **Week view and countdowns:** see a week at a glance, and count down the days to the reminders you pin.
- **Clocks and search:** your city's time and up to two more cities; search events, reminders and releases up to two years ahead.

</details>

<details>
<summary>Reminders, calendars, themes and accessibility</summary>

- **Offline reminders:** once, daily, weekly, monthly or yearly, with years since for birthdays and anniversaries, one-click reminders from Up next, with an early alert and a "10 minutes later" button. No account or internet needed.
- **Date tools:** convert between the Persian, Gregorian and lunar calendars (1304–1498 SH), count the days between two dates, and work out an age.
- **Tools:** move a date by any number of days; instalments for a bank loan, qard al-hasan, or four-part buying (SnapPay, TorobPay, DigiPay), with a monthly reminder; Persian digits and a Persian text clean-up on the text you copied; and checking a national ID, bank card (with its bank), Sheba, or mobile number, all on your computer.
- **Personal calendars:** read-only Google Calendar and iCal subscriptions, with an optional alert 10 minutes before each meeting.
- **Sky and prayer times:** the moment of Nowruz and each season, moon phases and signs, and prayer times for about 290 cities, all offline.
- **Themes:** eight themes, each in light and dark, painted by the app itself. The default follows the YoRHa Software look: warm paper, frosted panels and a seasonal accent colour.
- **Any screen:** the large window opens at one standard size in the middle of the screen, or fills it. It looks the same at Windows' 100%, 125% and 150% scaling and on Retina screens; the interface size can be changed in the settings or with Ctrl and + or −, and on a 4K screen left at 100% it grows by itself.
- **Keyboard and accessibility:** open it from anywhere with Ctrl+Alt+R (Windows) or Control+Option+R (Mac); every control works with Tab and Space and with screen readers (Narrator, NVDA, VoiceOver).

</details>

## Build from source

RoozPod 2 is a [Tauri 2](https://tauri.app) app: the calendar engine and the app are written in Rust (`core/`, `app/src-tauri/`), and the interface in HTML, CSS and plain JavaScript (`app/ui/`), shown by the system's own web view (WebView2 on Windows, WebKit on macOS). It needs [Rust](https://rustup.rs) and [Node.js](https://nodejs.org) 22.

```sh
cd app
npm install
npx tauri build --no-bundle                             # Windows: target/release/roozpod.exe
npx tauri build --target universal-apple-darwin         # macOS: RoozPod.app
```

The installers are made from those as the [desktop build](.github/workflows/desktop.yml) does: NSIS with `tools/installer.nsi` on Windows, and `tools/mac_widgets.sh` (the widget gallery's widgets) then `tools/macos-pkg.sh` on macOS. Test the calendar engine with:

```sh
cargo test -p roozpod-core
```

## Builds and releases

On every push, GitHub Actions builds RoozPod for Windows and macOS, runs the tests, installs it over the last release (checking that settings, reminders and notes move across), starts it, uninstalls it, and captures its windows. A new release is published when `RP_VERSION` in `src/version.h` changes, with the notes in `docs/releases/<tag>.md`; editing a published version's notes file updates its release page. The installers share one layout with every YoRHa Software app:

| | Windows | macOS |
|---|---|---|
| Installer | NSIS (`tools/installer.nsi`) | Installer package (`tools/macos-pkg.sh`) |
| Location | `C:\Program Files\YoRHa Software\RoozPod` (for every user; asks for administrator rights) | `/Applications/YoRHa Software/` |
| Menu | Start → YoRHa Software | Launchpad |

## Project layout

| Path | Contents |
|---|---|
| `core/` | The calendar engine in Rust: date conversion, events, holidays, search, prayer times and the sky |
| `app/src-tauri/` | The app: windows, tray and menu bar, reminders, notes, weather, sync and settings |
| `app/ui/` | The interface: every page, in HTML, CSS and JavaScript |
| `mac/widgets/` | The macOS widget gallery's widgets (Swift) |
| `src/version.h` | Version, publisher and copyright (a release is published when it changes) |
| `src/` | RoozPod 1 (C++, C and Objective-C), kept for reference and its engine's tests |
| `tools/` | Data, icons, installers and packages |

## Contributors

<table>
  <tr>
    <td align="center" width="140">
      <a href="https://github.com/da3m0nz"><img src="https://github.com/da3m0nz.png?size=160" width="72" alt=""><br><b>Da3m0nZ</b></a><br>
      <sub>Design · Product</sub>
    </td>
    <td align="center" width="140">
      <a href="https://github.com/claude"><img src="https://github.com/claude.png?size=160" width="72" alt=""><br><b>Claude</b></a><br>
      <sub>Engineering</sub>
    </td>
  </tr>
</table>

Ideas, bug reports and pull requests are welcome. See [CONTRIBUTING.md](.github/CONTRIBUTING.md).

## License

© 2026 YoRHa Software. RoozPod's code is released under the [GNU General Public License, version 3](LICENSE) or (at your option) any later version. The data, fonts and icons have their own licenses, in the `assets` folder: interface icons from [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons) (MIT) and weather icons from [Meteocons](https://github.com/basmilius/weather-icons) (MIT). RoozPod 2's notes editor is built on [Tiptap](https://github.com/ueberdosis/tiptap) and [ProseMirror](https://prosemirror.net) (MIT; see `app/ui/vendor/LICENSES-editor.txt`). Events come from [Persian Calendar](https://github.com/persian-calendar/events); see [SOURCES.md](SOURCES.md) for every source.

## ‏فارسی

‏**روزپاد** روز ماه شمسی را در نوار منوی مک یا نوار وظیفهٔ ویندوز نشان می‌دهد. روی عدد روز کلیک کنید تا مناسبت‌ها را ببینید، تاریخ شمسی را به میلادی و قمری تبدیل کنید یا برای یک روز یادآور بگذارید.

[نمای روشن](docs/screenshots/month-light.png) · [نمای تیره](docs/screenshots/month-dark.png) · [پنجرهٔ کوچک](docs/screenshots/small-dark.png)

### ‏دریافت

| ‏سیستم | ‏فایل | ‏محل نصب |
|---|---|---|
| ویندوز ۱۰ و ۱۱ (۶۴ بیتی) | [RoozPod-Windows-Setup.exe](https://github.com/da3m0nz/RoozPod/releases/latest/download/RoozPod-Windows-Setup.exe) | `C:\Program Files\YoRHa Software\RoozPod` |
| macOS ۱۲ به بعد (Apple Silicon و Intel) | [RoozPod-macOS.pkg](https://github.com/da3m0nz/RoozPod/releases/latest/download/RoozPod-macOS.pkg) | `/Applications/YoRHa Software` |

‏همهٔ برنامه‌های YoRHa Software در پوشهٔ **YoRHa Software** نصب می‌شوند. در ویندوز، فایل نصب دسترسی مدیر (Administrator) می‌گیرد و روزپاد را برای همهٔ کاربران نصب می‌کند و به پوشهٔ YoRHa Software در منوی Start اضافه می‌شود؛ حذف از «Settings ← Apps». نسخهٔ بدون نصب هم هست: [ویندوز (zip)](https://github.com/da3m0nz/RoozPod/releases/latest/download/RoozPod-Windows-x64.zip) و [مک (zip)](https://github.com/da3m0nz/RoozPod/releases/latest/download/RoozPod-macOS-Universal.zip). برنامه انتشار نسخهٔ تازه را خودش اطلاع می‌دهد.

### ‏نکتهٔ نصب

‏برنامه‌های YoRHa Software رایگان و متن‌باز هستند. ما گواهی پولی امضای دیجیتال نمی‌خریم؛ برای همین بار اولی که فایل نصب را اجرا می‌کنید، سیستم‌عامل هشدار می‌دهد. این طبیعی است: همهٔ نسخه‌ها را GitHub Actions مستقیماً از همین مخزن می‌سازد.

- ‏**ویندوز:** اگر پیام «Windows protected your PC» آمد، روی **More info** و بعد **Run anyway** بزنید. وقتی ویندوز برای دسترسی مدیر سؤال کرد، **Yes** را بزنید.
- ‏**مک:** اگر پیام داد که فایل نصب «cannot be opened»، روی **Done** بزنید. به **System Settings ← Privacy & Security** بروید، پایین صفحه کنار نام فایل روی **Open Anyway** بزنید و با رمز عبور تأیید کنید.

‏برای اطمینان از سالم بودن فایل، آن را با `SHA256SUMS.txt` همان نسخه مقایسه کنید.

### ‏امکانات

- ‏**تقویم ماه:** امروز با رنگ فصل، تعطیلات با رنگ قرمز و روزهای دارای یادآور با یک نقطه مشخص‌اند. با انتخاب «میلادی» یا «قمری» در پایین پنجره، روز همان تقویم زیر هر روز شمسی نمایش داده می‌شود. برای جابه‌جایی بین ماه‌ها از دکمه‌ها، چرخ ماوس یا کلیدهای Page Up و Page Down استفاده کنید. کلیدهای جهت روز انتخاب‌شده را جابه‌جا می‌کنند.
- ‏**کارت روز:** تاریخ شمسی، میلادی و قمری، اعلام تعطیلی و مناسبت‌های روز به تفکیک دسته. تاریخ را می‌توانید به‌صورت متنی یا عددی و با هر سه تقویم کپی کنید.
- ‏**کارت شناور:** با نگه داشتن نشانگر روی آیکون، خلاصهٔ امروز بدون کلیک نمایش داده می‌شود.
- ‏**پیش رو:** هفته‌به‌هفته، تاریخ انتشار آثار و رویدادهای دنیای سرگرمی، با فیلتر بازی، فیلم، سریال، موسیقی و رویداد. کارت روز فقط یک خط خلاصه از آن دارد.
- ‏**یادداشت:** یادداشت‌های رنگی با قالب‌بندی و لینک، که می‌توانند به یک روز تعلق داشته باشند و در جست‌وجو پیدا شوند. هر کدام را می‌توانید به‌صورت یادداشت چسبان (sticky note) روی دسکتاپ هم داشته باشید؛ قابل جابه‌جایی، با دو بار کلیک برای ویرایش.
- ‏**ویجت:** در مک، ویجت‌های «امروز»، «تقویم ماه» و «اوقات شرعی» در بخش ویجت‌های مک (روی دسکتاپ راست‌کلیک ← ویرایش ویجت‌ها). در هر دو سیستم، تقویم ماه کوچک و شیشه‌ای، کارت امروز و کارت اوقات شرعی روی دسکتاپ، هر کدام با آب‌وهوا؛ قابل جابه‌جایی و با دو بار کلیک برای باز کردن تقویم.
- ‏**آب‌وهوا:** دمای اکنون، ۲۴ ساعت آینده، پیش‌بینی ۱۶ روزه، کیفیت هوا (از نزدیک‌ترین ایستگاه سنجش، از WAQI) و هشدار پیش از باران، برف یا طوفان از [Open-Meteo](https://open-meteo.com)، در کارت روز، کارت شناور و ویجت‌ها. فقط مختصات شهر فرستاده می‌شود و می‌توانید آن را خاموش کنید.
- ‏**نمای هفته و شمارش معکوس:** یک هفته در یک نگاه، و شمارش روزهای مانده تا یادآورهایی که سنجاق می‌کنید.
- ‏**همگام‌سازی:** یادآورها و یادداشت‌ها در پوشه‌ای که انتخاب می‌کنید (مثل iCloud Drive یا OneDrive) نگه داشته می‌شوند تا روی چند رایانه در دسترس باشند.
- ‏**ابزارهای بیشتر:** روزهای کاری بین دو تاریخ، ساعت جهانی، جهت قبله، و «در چنین روزی» از ویکی‌پدیای فارسی.
- ‏**ساعت:** ساعت شهر شما کنار نام ماه و تا دو شهر دیگر به انتخاب شما، در تقویم و کارت شناور.
- ‏**جست‌وجو:** با تایپ کردن، مناسبت‌ها، یادآورها و رویدادهای سرگرمی تا دو سال آینده پیدا می‌شوند.
- ‏**یادآور آفلاین:** یادآور یک‌باره، روزانه، هفتگی، ماهانه یا سالانه، با شمارش سال برای تولد و سالگرد، و افزودن با یک کلیک از «پیش رو»، با انتخاب تاریخ با چرخ‌های روز و ماه و سال، بدون نیاز به حساب کاربری یا اینترنت. هشدار یک ساعت یا یک روز زودتر، دکمهٔ «۱۰ دقیقهٔ بعد» روی اعلان، و ذخیره و بازیابی یادآورها در یک فایل.
- ‏**تبدیل تاریخ** بین شمسی، میلادی و قمری، از ۱۳۰۴ تا ۱۴۹۸ شمسی، با چرخ‌های تاریخ. **فاصلهٔ دو تاریخ** به روز، هفته و سال و ماه، و **«من چند سالمه؟!»** که سن را به روش رسمی آمریکا و اروپا حساب می‌کند.
- ‏**ابزار:** جابه‌جایی تاریخ به هر تعداد روز. محاسبهٔ اقساط وام بانکی، قرض‌الحسنه، یا خرید چهار قسطی (اسنپ‌پی، ترب‌پی، دیجی‌پی) با یادآور ماهانه. تبدیل اعداد و ویرایش متن فارسیِ کپی‌شده. و بررسی کد ملی، کارت بانکی (با نام بانک)، شبا، یا شمارهٔ موبایل، همه روی کامپیوتر خودتان.
- ‏**دنیای سرگرمی:** تاریخ انتشار بازی‌ها، فیلم‌ها، سریال‌ها و آلبوم‌های مهم، و رویدادهای فناوری و بازی (WWDC، The Game Awards، Summer Game Fest…)، جشنواره‌ها و مراسم (اسکار، گرمی، کوچلا…) و مسابقات ورزشی بزرگ (فینال لیگ قهرمانان، سوپربول، جام جهانی، المپیک…). فهرست هر روز از TMDB، IGDB، Wikidata و ویکی‌پدیا ساخته می‌شود، تأخیرها و تاریخ‌های تقریبی را نشان می‌دهد و پس از دریافت بدون اینترنت هم دیده می‌شود. پیش‌فرض خاموش است.
- ‏**راه‌اندازی بار اول:** خوش‌آمدگویی و چند مرحلهٔ کوتاه برای انتخاب تقویم‌ها، رویدادها، شهر، سرگرمی و رفتار برنامه.
- ‏**کلید میانبر:** تقویم با Ctrl+Alt+R در ویندوز و Control+Option+R در مک از هر جایی باز می‌شود.
- ‏**تقویم شخصی:** اتصال فقط‌خواندنی به Google Calendar و هر تقویم iCal. اعلان ۱۰ دقیقه پیش از قرار هم قابل فعال شدن است.
- ‏**تم‌ها:** هشت تم با پس‌زمینه و پنل‌های مخصوص خودشان، هر کدام در حالت روشن و تیره: فصلی (رنگ‌ها با هر فصل عوض می‌شوند)، مینیمال (سفید و مشکی با قرمز تیره)، شیشه‌ای، شب پرستاره (با الهام از ونگوگ)، گیبلی (با الهام از آسمان انیمه‌های استودیو گیبلی)، یورها (با الهام از نیر: اتوماتا)، رترو (غروب نئونی) و وایس‌سیتی (با الهام از GTA VI). همهٔ پس‌زمینه‌ها در خود برنامه نقاشی می‌شوند و بدون اینترنت کار می‌کنند.
- ‏**هر صفحه‌ای:** پنجرهٔ بزرگ با یک اندازهٔ استاندارد وسط صفحه باز می‌شود، یا تمام‌صفحه. در مقیاس‌های ۱۰۰، ۱۲۵، و ۱۵۰ درصد ویندوز و صفحه‌های رتینا یکسان دیده می‌شود. اندازهٔ رابط در تنظیمات یا با Ctrl و + یا − عوض می‌شود، و روی صفحهٔ 4K با مقیاس ۱۰۰٪ خودش بزرگ‌تر می‌شود.
- ‏**ظاهر:** طراحی مشترک نرم‌افزارهای YoRHa Software با زمینهٔ کاغذی گرم، پنل‌های شیشه‌ای مات، تیترهای دوران و نوری که همراه نشانگر روی پنل‌ها حرکت می‌کند. هماهنگ با حالت روشن و تیرهٔ سیستم. رنگ‌های زمینه و رنگ تأکید با هر فصل عوض می‌شوند: سبز و صورتی در بهار، طلایی در تابستان، نارنجی خاکی در پاییز و آبی در زمستان. پنجره با یک حرکت نرم باز و بسته می‌شود.
- ‏**آسمان:** لحظهٔ تحویل سال و آغاز فصل‌ها، قمر در عقرب، اهلهٔ ماه با شکل دقیقش، برج خورشید و ماه، و حیوان سال؛ همه آفلاین و به وقت محلی.
- ‏**اوقات شرعی:** اذان صبح، طلوع خورشید، اذان ظهر، غروب خورشید، اذان مغرب و نیمه‌شب شرعی (یا پنج وقت نماز در روش‌های اهل سنت) برای حدود ۲۹۰ شهر ایران و جهان، از جمله همهٔ پایتخت‌ها، به وقت محلی همان شهر. روش مؤسسهٔ ژئوفیزیک دانشگاه تهران پیش‌فرض است و روش‌های قم، رابطهٔ جهان اسلام، ام‌القری، مصر، کراچی و آمریکای شمالی هم هست. اعلان بی‌صدای اذان اختیاری است.
- ‏**دسترسی‌پذیری:** همهٔ دکمه‌ها با صفحه‌خوان‌ها (Narrator و NVDA در ویندوز، VoiceOver در مک) خوانده و فشرده می‌شوند و با Tab و Space از صفحه‌کلید در دسترس‌اند.
- ‏**نسخهٔ تازه:** روزی یک بار بررسی می‌شود و اگر نسخهٔ تازه‌ای منتشر شده باشد، یک اعلان بی‌صدا نشان داده می‌شود. فقط نشانی عمومی انتشارهای GitHub خوانده می‌شود و می‌توانید این کار را در تنظیمات خاموش کنید.
- ‏**دسته‌های رویداد:** رسمی ایران، ایران باستان، بین‌المللی (شامل مناسبت‌های آمریکا مثل روز شکرگزاری، روز استقلال، روز یادبود و روز کارگر، و مناسبت‌های مسیحی مثل عید پاک و کریسمس)، شیعی، اصناف و مشاغل و شخصی. هر دسته جداگانه روشن یا خاموش می‌شود. نام دری ماه‌های شمسی (حمل، ثور…) و نام انگلیسی ماه‌های میلادی هم قابل انتخاب است.

‏تصویرهای [پنجرهٔ بزرگ](docs/screenshots/month-light.png) و [پنجرهٔ کوچک](docs/screenshots/small-dark.png) را ببینید.

### ‏استفاده

| ‏کار | ‏مک | ‏ویندوز |
|---|---|---|
| ‏باز کردن تقویم | ‏کلیک روی آیکون نوار منو | ‏کلیک روی آیکون کنار ساعت |
| ‏منوی میان‌بُر (تبدیل تاریخ، تنظیمات، خروج) | ‏راست‌کلیک یا Control-کلیک | ‏راست‌کلیک |
| ‏خلاصهٔ امروز | ‏نگه داشتن نشانگر روی آیکون | ‏نگه داشتن نشانگر روی آیکون |
| ‏بستن | ‏کلیک بیرون از پنجره یا Esc | ‏کلیک بیرون از پنجره یا Esc |

‏در ویندوز اگر آیکون در بخش آیکون‌های پنهان قرار گرفت، آن را به کنار ساعت بکشید تا همیشه دیده شود.

#### اتصال Google Calendar

‏۱. در نسخهٔ وب Google Calendar به **Settings** بروید و تقویم مورد نظر را از **Settings for my calendars** انتخاب کنید.
‏۲. در بخش **Integrate calendar**، نشانی **Secret address in iCal format** را کپی کنید.
‏۳. در روزپاد مسیر **تنظیمات ← رویدادها و تقویم‌های شخصی ← اتصال Google Calendar یا iCal** را باز کنید. نشانی را وارد کنید و «ذخیره و همگام‌سازی» را بزنید.

‏تا پنج نشانی HTTPS پذیرفته می‌شود و هر نشانی باید در یک سطر باشد. رویدادهای امروز و قرارهای هفت روز آینده حدود هر ۱۵ دقیقه دریافت می‌شوند. نشانی‌ها در مک در Keychain و در ویندوز با DPAPI رمزگذاری و نگهداری می‌شوند. اگر مدیر حساب Google Workspace امکان نشانی خصوصی را بسته باشد، از یک اشتراک iCal دیگر استفاده کنید.

### ‏داده‌ها

- ‏مناسبت‌ها از [Persian Calendar](https://github.com/persian-calendar/events) گرفته شده‌اند. مبنای تقویم رسمی ایران در این نسخه تقویم ۱۴۰۵ مرکز تقویم دانشگاه تهران است و جمعه‌ها تعطیل هفتگی‌اند.
- ‏تبدیل تاریخ و کبیسه‌ها بر پایهٔ [جدول‌های Persian Calendar](https://github.com/persian-calendar/calendar) است. پس از ۱۴۰۵، تاریخ قمری با برچسب «محاسباتی» و تعطیلات قمری با برچسب «پیش‌بینی‌شده» نمایش داده می‌شوند.
- ‏مناسبت‌های آمریکا از [فهرست تعطیلات فدرال](https://www.opm.gov/policy-data-oversight/pay-leave/federal-holidays/) و [Time and Date](https://www.timeanddate.com/holidays/us/) گرفته شده‌اند و تاریخ عید پاک با روش محاسبهٔ گریگوری به‌دست می‌آید.
- ‏متن‌ها با فونت [وزیرمتن](https://github.com/rastikerdar/vazirmatn) (مجوز OFL) و تیترها با فونت دوران ([فونت‌ایران](https://fontiran.com)) نوشته می‌شوند. دوران فونتی تجاری است که با مجوز ناشر همراه روزپاد توزیع می‌شود و مشمول مجوز GPL برنامه نیست؛ برای استفاده از آن در پروژه‌های دیگر باید از فونت‌ایران مجوز بگیرید. مجوز فونت و داده‌ها در پوشهٔ `assets` قرار دارد.
- ‏تقویم‌های عمومی، آسمان و اوقات شرعی کاملاً آفلاین کار می‌کنند. برنامه هیچ اطلاعات شخصی‌ای ارسال نمی‌کند؛ تنها ارتباط‌ها دریافت تقویم‌های شخصیِ خودتان، بررسی روزانهٔ نسخهٔ تازه در GitHub، فهرست دنیای سرگرمی (اگر روشن باشد)، آب‌وهوا (فقط مختصات شهر انتخاب‌شده، قابل خاموش کردن) و «در چنین روزی» از ویکی‌پدیا است.
- ‏داده‌ها سالی یک بار با تقویم رسمی تازه به‌روز می‌شوند؛ روش کار در [راهنمای نگهداری](docs/MAINTENANCE.md) آمده است.

‏[منابع و روش دسته‌بندی رویدادها](SOURCES.md)

### ‏ساخت از سورس

‏روزپاد ۲ یک برنامهٔ Tauri 2 است: موتور تقویم و خود برنامه با Rust نوشته شده‌اند (`core/` و `app/src-tauri/`) و رابط کاربری با HTML، CSS و JavaScript ساده (`app/ui/`) که با نمایشگر وب خود سیستم نشان داده می‌شود (WebView2 در ویندوز و WebKit در مک). برای ساخت، Rust و Node.js 22 لازم است.

</div>

```sh
cd app
npm install
npx tauri build --no-bundle                             # Windows: target/release/roozpod.exe
npx tauri build --target universal-apple-darwin         # macOS: RoozPod.app
```

<div dir="rtl">

‏نصب‌کننده‌ها همان‌طور که در [ساخت خودکار](.github/workflows/desktop.yml) آمده ساخته می‌شوند: در ویندوز با NSIS و `tools/installer.nsi`، و در مک با `tools/mac_widgets.sh` (ویجت‌های مک) و سپس `tools/macos-pkg.sh`.

</div>

<div dir="rtl">

‏آزمون موتور تقویم:

</div>

```sh
cargo test -p roozpod-core
```

<div dir="rtl">

| ‏مسیر | ‏محتوا |
|---|---|
| `core/` | ‏موتور تقویم با Rust: تبدیل تاریخ، رویدادها، تعطیلات، جست‌وجو، اوقات شرعی و آسمان |
| `app/src-tauri/` | ‏خود برنامه: پنجره‌ها، نوار وظیفه و نوار منو، یادآورها، یادداشت‌ها، آب‌وهوا، همگام‌سازی و تنظیمات |
| `app/ui/` | ‏رابط کاربری: همهٔ صفحه‌ها با HTML، CSS و JavaScript |
| `mac/widgets/` | ‏ویجت‌های مک (Swift) |
| `src/version.h` | ‏نسخه، ناشر و متن حق نشر (با تغییرش نسخهٔ تازه منتشر می‌شود) |
| `src/` | ‏روزپاد ۱ (C++، C و Objective-C)، برای مرجع و آزمون‌های موتور |
| `tools/` | ‏ساخت داده، آیکون‌ها، نصب‌کننده‌ها و بسته‌ها |

‏با هر push، GitHub Actions نسخهٔ ویندوز و مک را از سورس می‌سازد، آزمون‌ها را اجرا می‌کند، برنامه را روی آخرین نسخهٔ منتشرشده نصب می‌کند (و بررسی می‌کند تنظیمات، یادآورها و یادداشت‌ها منتقل شوند)، اجرا و حذفش می‌کند و از پنجره‌ها اسکرین‌شات می‌گیرد. با تغییر `RP_VERSION` در `src/version.h`، نسخهٔ جدید با یادداشت‌های `docs/releases/<tag>.md` در صفحهٔ Releases منتشر می‌شود.

#### ‏مجوز

‏© ۲۰۲۶ YoRHa Software. کد روزپاد تحت [مجوز GPL نسخهٔ ۳](LICENSE) منتشر شده است. داده‌ها، فونت‌ها و آیکون‌ها مجوز خودشان را دارند (پوشهٔ `assets`): آیکون‌های برنامه از [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons) (مجوز MIT) و آیکون‌های آب‌وهوا از [Meteocons](https://github.com/basmilius/weather-icons) (مجوز MIT). ویرایشگر یادداشت روزپاد ۲ بر پایهٔ [Tiptap](https://github.com/ueberdosis/tiptap) و [ProseMirror](https://prosemirror.net) (مجوز MIT) ساخته شده است.

</div>

---

<p align="center">
  <a href="https://github.com/da3m0nz">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset=".github/brand/logo-paper.svg">
      <img src=".github/brand/logo-ink.svg" alt="YoRHa Software" height="40">
    </picture>
  </a>
</p>
<p align="center"><sub>Designed by <a href="https://github.com/da3m0nz">Da3m0nZ</a> · Built with <a href="https://github.com/claude">Claude</a> · © 2026 YoRHa Software</sub></p>
