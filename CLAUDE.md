# RoozPod (روزپاد)

A Persian (Solar Hijri) calendar for the macOS menu bar and the Windows taskbar. The calendar engine is C++ (`src/core.cpp`); the interface is C on Windows (`src/windows.c`) and Objective-C on macOS (`src/mac.m`), sharing one design (`src/planner.h`, `src/design.h`, `src/theme.h`). There is no Linux version.

## This project
- Build: `python tools/build.py` (macOS) or `python tools/build.py windows` (needs Zig 0.13 and NSIS). Packages are written to `downloads/`.
- Test the engine: `cc -O2 src/core.cpp tests/core.c -o /tmp/roozpod-test -lstdc++ && /tmp/roozpod-test`. Preview every page with `python tools/type_atlas.py && python tools/preview.py preview.png`.
- The interface is Persian first. Text is drawn by the app itself with Vazirmatn (body) and Doran (headings); keep both.
- Installers:
  - Windows: `tools/installer.nsi`; it moves copies from the old `%LOCALAPPDATA%\Programs\RoozPod` location.
  - macOS: `tools/macos-pkg.sh` (shared with every YoRHa Software app), called from `tools/package.py`. `RoozPod-macOS.dmg` still ships, holding the `.pkg`, because 1.4.4 and earlier download it to update.
  - Installer artwork: `tools/installer/`, from the brand kit.
- In-app update links point at `RoozPod-Windows-Setup.exe` (`src/windows.c`) and `RoozPod-macOS.pkg` (`src/mac.m`). Don't rename those files.
- CI: `.github/workflows/desktop.yml` builds, tests, installs and uninstalls on every push and pull request.
- Release:
  1. Change `RP_VERSION` and `RP_VERSION_FA` in `src/version.h`.
  2. Write the notes in Persian in `docs/RELEASE.md`.
  3. Merge to `main`: `.github/workflows/release.yml` publishes the release automatically.
- Calendar data is updated once a year; see `docs/MAINTENANCE.md`.

## YoRHa Software rules (shared by every YoRHa Software project)

This project is made by **YoRHa Software** (designer and owner: Da3m0nZ, https://github.com/da3m0nz). All YoRHa Software projects must look, read and install the same way. The full brand guide and the artwork generator are in the `brand-kit/` folder of https://github.com/da3m0nz/da3m0nz. Follow these rules in every change.

### Brand
- Palette: paper `#F2F1EC` (background), paper-mid `#E8E5DC`, hairline `#D9D6CC`, ink `#1F1E1C` (text), ink-deep `#14140F` (dark background), mute `#6E6D66` (captions), gold `#E0A23B` (the one brand accent), blue `#3B4FD2` (AI, code, build), coral `#E2664C` (errors), moss `#4F8A5B` (success). Gold and coral are never text colours on paper: use gold-deep `#886000` or coral-deep `#B04028` for text.
- Brand artwork (banners, badges, social preview, installer images) uses **only Inter (English) and Vazirmatn (Persian)**, with text converted to outlines. Labels are Inter SemiBold in capitals with wide letter spacing (`DESKTOP  ·  FREE`).
- Never draw or edit brand artwork by hand: regenerate it with `brand-kit/make.py` and copy the output into `.github/brand/` (README artwork) and the installer art folder. Every image has a light and a dark version where GitHub can show either.
- The logo files are `.github/brand/logo-ink.svg` (light backgrounds) and `logo-paper.svg` (dark). Don't recolour, stretch or redraw them.
- The fonts inside the app itself (for example Doran) stay as they are; the owner holds the license for them.

### README layout
Keep this order and these blocks (they come from `brand-kit/readme_parts.py`, so other projects match):
1. Banner (`<picture>` with `banner-dark.svg` / `banner-light.svg`), the three badges, and the link row.
2. English: short intro and screenshot, **Download** (table: Platform | File | Installs to), **Installation notice**, **Features**, **Build from source**, **Builds and releases**, project-specific sections, **Contributors**, **License**.
3. `## فارسی` inside `<div dir="rtl">`: the same content in Persian (دریافت, نکتهٔ نصب, امکانات, …).
4. The footer with the YoRHa Software logo and "Designed by Da3m0nZ · Built with Claude · © YoRHa Software".

**Contributors** always lists Da3m0nZ (Design · Product) and Claude (Engineering). Don't remove the Installation notice: it tells people how to get past the Windows and macOS warnings.

### Installers and releases
- Every installer puts the app in a **YoRHa Software** folder:
  - Windows: `C:\YoRHa Software\<App>`, per user (no administrator rights), Start menu folder **YoRHa Software**.
  - macOS: `/Applications/YoRHa Software/<App>.app`, built as a `.pkg` with `macos-pkg.sh` (shared, keep it identical in every project).
  - Linux: `/opt/yorha-software/<app>`, with a link in `/usr/bin`.
- Installers are in **English**, short and plain: Welcome → Folder → Install → Finish. Publisher is always **YoRHa Software**. Use the installer artwork from the brand kit. Don't add extra pages, options or bundled software.
- Release file names don't change, because download links and in-app updates depend on them: `<App>-Windows-Setup.exe`, `<App>-macOS.pkg`, `<App>-Linux-amd64.deb`, `<App>-Linux-x86_64.AppImage`. Every release also has `SHA256SUMS.txt`.
- The apps are **not code-signed with paid certificates** (the project is free). macOS apps are signed ad hoc (free) so they run on Apple Silicon. Never add a step that needs a paid certificate, and keep the README's Installation notice in line with what the installers really do.
- If an app's install location ever changes, migrate existing installs (move the files and keep "open at login" working), as the current installers do.
- Release notes: write this version's changes in `docs/RELEASE.md`. CI adds them to the shared template in `.github/RELEASE_TEMPLATE.md` (download table and installation notice).
- Versions follow semantic versioning: `x.y.Z` fixes, `x.Y.0` features, `X.0.0` big changes.

### Working on the code
- Every change goes through a pull request. Merge only when CI is green: CI builds every installer and installs and uninstalls it on clean machines.
- Write commit messages and code comments in plain English. The app's interface text is written in plain, short sentences in both English and Persian.
- License: **GNU GPL v3 or later**. Fonts, sounds and data that ship with the app keep their own licenses (see the README and their credit files). Don't add dependencies whose license isn't compatible with GPL v3.
- Community files (`.github/CONTRIBUTING.md`, `CODE_OF_CONDUCT.md`, `SECURITY.md`, issue forms, pull request and release templates) are shared by every project: change them in the brand kit and copy them to every project.
