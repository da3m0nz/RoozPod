"""Package binaries compiled from src. Run from any directory."""
import os
import re
import plistlib
import shutil
import struct
import subprocess
import sys
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
from PIL import Image

root=Path(__file__).resolve().parents[1]
build=root/'build'
dist=root/'downloads'
dist.mkdir(exist_ok=True)
def include(folder):
    for name in ("LICENSE","LICENSE-duktape.txt"):
        shutil.copy2(root/'assets/ical'/name,folder/('ical-'+name))
    shutil.copy2(build/'type.bin',folder/'type.bin')
    for file in ('Vazirmatn-Regular.ttf','Vazirmatn-Bold.ttf','NotoNaskhArabic-Medium.ttf','OFL.txt','OFL-NotoNaskhArabic.txt','COPYING-events','LICENSE-calendar'):
        shutil.copy2(root/'assets'/file,folder/file)
def archive(name, folder):
    with ZipFile(dist/name,'w',ZIP_DEFLATED,compresslevel=9) as z:
        for f in sorted(folder.rglob('*')):
            if f.is_file():z.write(f, str(f.relative_to(folder.parent)))
if 'windows' in sys.argv:
    target=build/'Windows'
    include(target)
    archive('RoozPod-Windows-x64.zip',target)
if 'mac' in sys.argv:
    app=build/'RoozPod.app'
    if app.exists():shutil.rmtree(app)
    resources=app/'Contents/Resources'
    icons=resources/'icons'
    icons.mkdir(parents=True)
    for f in (build/'icons').glob('[01]-*.png'):shutil.copy2(f,icons)
    include(resources)
    Image.open(build/'icons/launcher.png').save(resources/'RoozPod.icns')
    header=(root/'src/version.h').read_text(encoding='utf-8')
    define=lambda k:re.search(r'#define '+k+r' "([^"]*)"',header).group(1)
    version=define('RP_VERSION')
    with (app/'Contents/Info.plist').open('wb') as f:
        plistlib.dump(dict(CFBundleExecutable='RoozPod',CFBundleName='RoozPod',CFBundleDisplayName='روزپاد',CFBundleIdentifier='io.github.da3m0nz.RoozPod',CFBundleIconFile='RoozPod.icns',CFBundlePackageType='APPL',CFBundleVersion=version,CFBundleShortVersionString=version,NSHumanReadableCopyright=f"{define('RP_PUBLISHER')} © {define('RP_YEAR')}",LSMinimumSystemVersion='12.0',LSUIElement=True,NSHighResolutionCapable=True),f)
    binary=app/'Contents/MacOS/RoozPod'
    binary.parent.mkdir()
    slices=[(build/f'RoozPod-{arch}').read_bytes() for arch in ('x86_64','aarch64')]
    header=bytearray(struct.pack('>II',0xcafebabe,len(slices)))
    offset=16384
    contents=bytearray()
    for i,data in enumerate(slices):
        cpu,sub=struct.unpack_from('<II',data,4)
        header.extend(struct.pack('>IIIII',cpu,sub,offset,len(data),14))
        contents.extend(data)
        padding=(-len(data))%16384 if i==0 else 0
        contents.extend(bytes(padding));offset+=len(data)+padding
    binary.write_bytes(header.ljust(16384,b'\0')+contents);binary.chmod(0o755)
    if 'RCODESIGN' in os.environ:subprocess.run([os.environ['RCODESIGN'],'sign',str(app)],check=True)
    else:subprocess.run(['codesign','--force','--sign','-',str(app)],check=True)
    archive('RoozPod-macOS-Universal.zip',app)
