"""Native builds: python tools/build.py (requires Pillow and Zig 0.13 on Windows)."""
import os, platform, subprocess, sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
os.chdir(root)
def run(*args, cwd=None):subprocess.run(args,cwd=cwd,check=True)
run(sys.executable,'tools/feed_build.py')
run(sys.executable,'tools/generate.py')
run(sys.executable,'tools/icons.py')
run(sys.executable,'tools/type_atlas.py')
if sys.platform=='win32':
    zig=os.environ.get('ZIG','zig')
    (root/'build/Windows').mkdir(exist_ok=True)
    run(zig,'rc','/fo','icons.res','icons.rc',cwd=root/'build/icons')
    run(zig,'cc','-target','x86_64-windows-gnu','-Os','-s','-municode','-Wl,--subsystem,windows','src/windows.c','src/core.cpp','src/feed.c','build/ical/duktape.c','build/icons/icons.res','-lwinhttp','-lcrypt32','-lshell32','-ladvapi32','-lgdi32','-luser32','-o','build/Windows/RoozPod.exe')
    target='windows'
elif sys.platform=='darwin':
    for arch,file_arch in [('arm64','aarch64'),('x86_64','x86_64')]:
        run('xcrun','clang','-arch',arch,'-mmacosx-version-min=12.0','-Os','-fobjc-arc','src/mac.m','src/core.cpp','src/feed.c','build/ical/duktape.c','-framework','Security','-framework','Cocoa','-framework','QuartzCore','-framework','CoreText','-o',f'build/RoozPod-{file_arch}')
    target='mac'
else:sys.exit('Run native builds on Windows or macOS.')
run(sys.executable,'tools/package.py',target)
