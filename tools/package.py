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
    for file in ('Vazirmatn-Regular.ttf','Vazirmatn-Bold.ttf','Doran-Bold.ttf','OFL.txt','COPYING-events','LICENSE-calendar'):
        shutil.copy2(root/'assets'/file,folder/file)
def archive(name, folder):
    with ZipFile(dist/name,'w',ZIP_DEFLATED,compresslevel=9) as z:
        for f in sorted(folder.rglob('*')):
            if f.is_file():z.write(f, str(f.relative_to(folder.parent)))
header=(root/'src/version.h').read_text(encoding='utf-8')
define=lambda k:re.search(r'#define '+k+r' "([^"]*)"',header).group(1)
if 'windows' in sys.argv:
    target=build/'Windows'
    include(target)
    archive('RoozPod-Windows-x64.zip',target)
    # Installer, when NSIS is available (Windows: choco install nsis; Linux: apt install nsis).
    makensis=shutil.which('makensis') or next((p for p in (r'C:\Program Files (x86)\NSIS\makensis.exe',r'C:\Program Files\NSIS\makensis.exe') if os.path.exists(p)),None)
    if makensis:
        subprocess.run([makensis,'-V2',f"-DVERSION={define('RP_VERSION')}",f"-DYEAR={define('RP_YEAR')}",f'-DSOURCE={target}',
            f"-DICON={build/'icons'/'launcher.ico'}",f"-DART={root/'tools'/'installer'}",f"-DOUT={dist/'RoozPod-Windows-Setup.exe'}",str(root/'tools'/'installer.nsi')],check=True)
    elif os.environ.get('CI'):sys.exit('makensis not found: install NSIS to build the Windows installer')
    else:print('makensis not found: skipping the Windows installer')
if 'mac' in sys.argv:
    app=build/'RoozPod.app'
    if app.exists():shutil.rmtree(app)
    resources=app/'Contents/Resources'
    icons=resources/'icons'
    icons.mkdir(parents=True)
    for f in (build/'icons').glob('[01]-*.png'):shutil.copy2(f,icons)
    include(resources)
    Image.open(build/'icons/launcher.png').save(resources/'RoozPod.icns')
    version=define('RP_VERSION')
    copyright=f"{define('RP_PUBLISHER')} © {define('RP_YEAR')}"   # read now: `header` is reused for the binary below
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
    # The widgets (mac/widgets): an app extension in Contents/PlugIns, sandboxed as WidgetKit requires, signed before the app.
    appex=app/'Contents/PlugIns/RoozPodWidgets.appex'
    (appex/'Contents/MacOS').mkdir(parents=True);(appex/'Contents/Resources').mkdir()
    subprocess.run(['xcrun','lipo','-create',str(build/'RoozPodWidgets-x86_64'),str(build/'RoozPodWidgets-aarch64'),'-output',str(appex/'Contents/MacOS/RoozPodWidgets')],check=True)
    for file in ('Vazirmatn-Regular.ttf','Vazirmatn-Bold.ttf','Doran-Bold.ttf','OFL.txt'):shutil.copy2(root/'assets'/file,appex/'Contents/Resources'/file)
    with (appex/'Contents/Info.plist').open('wb') as f:
        plistlib.dump(dict(CFBundleExecutable='RoozPodWidgets',CFBundleName='RoozPodWidgets',CFBundleDisplayName='روزپاد',CFBundleIdentifier='io.github.da3m0nz.RoozPod.Widgets',
            CFBundlePackageType='XPC!',CFBundleInfoDictionaryVersion='6.0',CFBundleVersion=version,CFBundleShortVersionString=version,CFBundleSupportedPlatforms=['MacOSX'],
            LSMinimumSystemVersion='12.0',NSHumanReadableCopyright=copyright,
            NSExtension=dict(NSExtensionPointIdentifier='com.apple.widgetkit-extension')),f)
    subprocess.run(['codesign','--force','--sign','-','--entitlements',str(root/'mac/widgets/RoozPodWidgets.entitlements'),str(appex)],check=True)
    if 'RCODESIGN' in os.environ:subprocess.run([os.environ['RCODESIGN'],'sign',str(app)],check=True)
    else:subprocess.run(['codesign','--force','--sign','-',str(app)],check=True)
    archive('RoozPod-macOS-Universal.zip',app)
    # Installer package: installs to /Applications/YoRHa Software/RoozPod.app (tools/macos-pkg.sh).
    pkg=dist/'RoozPod-macOS.pkg'
    subprocess.run(['bash',str(root/'tools'/'macos-pkg.sh'),str(app),version,str(root/'tools'/'installer'/'installer-background.png'),str(pkg)],check=True)
    # RoozPod 1.4.4 and earlier download RoozPod-macOS.dmg to update: it now holds the installer package.
    stage=build/'dmg'
    if stage.exists():shutil.rmtree(stage)
    stage.mkdir()
    shutil.copy2(pkg,stage/'Install RoozPod.pkg')
    dmg=dist/'RoozPod-macOS.dmg'
    if dmg.exists():dmg.unlink()
    subprocess.run(['hdiutil','create','-volname','RoozPod','-srcfolder',str(stage),'-ov','-format','UDZO',str(dmg)],check=True)
