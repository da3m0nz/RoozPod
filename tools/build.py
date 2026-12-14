"""Build RoozPod: python tools/build.py [windows|mac]

Without an argument the current system is built. Windows builds need Zig 0.13
(set ZIG to its path if it is not on PATH) and also work from Linux or macOS;
macOS builds need the Xcode command line tools. Packages go to downloads/."""
import os, subprocess, sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
os.chdir(root)
def run(*args, cwd=None):subprocess.run(args,cwd=cwd,check=True)
target=sys.argv[1] if len(sys.argv)>1 else 'windows' if sys.platform=='win32' else 'mac' if sys.platform=='darwin' else ''
if target not in ('windows','mac'):sys.exit('Usage: python tools/build.py [windows|mac]')
for step in ('feed_build','generate','icons','type_atlas'):run(sys.executable,f'tools/{step}.py')
# The WAQI key for the air quality (GitHub secret WAQI_TOKEN); without it the app uses Open-Meteo.
token=''.join(ch for ch in os.environ.get('WAQI_TOKEN','') if ch.isalnum())
defines=[f'-DRP_WAQI_TOKEN="{token}"'] if token else []
if target=='windows':
    zig=os.environ.get('ZIG','zig')
    (root/'build/Windows').mkdir(parents=True,exist_ok=True)
    run(zig,'rc','/fo','icons.res','icons.rc',cwd=root/'build/icons')
    run(zig,'cc',*defines,'-target','x86_64-windows-gnu','-Os','-s','-municode','-Wl,--subsystem,windows','src/windows.c','src/core.cpp','src/feed.c','build/ical/duktape.c','build/icons/icons.res','-lwinhttp','-lcrypt32','-lshell32','-ladvapi32','-lgdi32','-luser32','-o','build/Windows/RoozPod.exe')
else:
    for arch,file_arch in [('arm64','aarch64'),('x86_64','x86_64')]:
        run('xcrun','clang',*defines,'-arch',arch,'-mmacosx-version-min=12.0','-Os','-fobjc-arc','src/mac.m','src/core.cpp','src/feed.c','build/ical/duktape.c','-framework','Security','-framework','Cocoa','-framework','QuartzCore','-framework','Carbon','-framework','CoreText','-o',f'build/RoozPod-{file_arch}')
        # The widgets for the macOS widget gallery: a WidgetKit extension in Swift (mac/widgets).
        run('xcrun','swiftc','-target',f'{arch}-apple-macos12.0','-parse-as-library','-application-extension','-O','-module-name','RoozPodWidgets',
            'mac/widgets/RoozPodWidgets.swift','-framework','WidgetKit','-framework','SwiftUI','-o',f'build/RoozPodWidgets-{file_arch}')
run(sys.executable,'tools/package.py',target)
