"""Apple Silicon build. Only --install copies to user MediaCore."""
from pathlib import Path
import tempfile,os,sys,subprocess,plistlib,shutil,datetime
base=Path(__file__).resolve().parent
os.chdir(base)
sdk=Path(os.environ.get("AE_SDK_PATH","../.local/sdk")).expanduser().resolve()
if (sdk/'Examples').exists(): sdk/='Examples'
if not (sdk/'Headers/AE_Effect.h').exists(): sys.exit("Set AE_SDK_PATH to Adobe SDK Examples")
def run(*args): subprocess.run(args,check=True)
dirs=[sdk/d for d in ('Headers','Headers/SP','Util','Resources')]+[base]
bundle=base.parent/'dist/GlyphFlow.plugin'
c=bundle/'Contents'
for d in ('MacOS','Resources'): (c/d).mkdir(exist_ok=True,parents=True)
flags=['-std=c++17','-arch','arm64','-O3','-ffp-contract=off','-mmacosx-version-min=14.0']
with tempfile.TemporaryDirectory() as tmp:
    test=Path(tmp)/'core-test'
    run('clang++',*flags,'test.cpp','-o',test)
    run(test)
run('clang++',*flags,'-bundle','-fvisibility=hidden',*['-I'+str(i) for i in dirs],'Plugin.cpp','-o',c/'MacOS/GlyphFlow')
run('Rez','-d','SystemSevenOrLater=1','-d','__MACH__=1','-d','AE_OS_MAC=1','-arch','arm64','-useDF','-script','Roman',*[a for i in dirs for a in ('-i',i)],'GlyphFlow.r','-o',c/'Resources/GlyphFlow.rsrc')
(c/'Info.plist').write_bytes(plistlib.dumps(dict(CFBundleExecutable='GlyphFlow',CFBundleIdentifier='com.mashao.GlyphFlow',CFBundleName='GlyphFlow',CFBundlePackageType='eFKT',CFBundleSignature='FXTC',CFBundleVersion='0.3.0',CFBundleShortVersionString='0.3.0')))
run('codesign','--force','--sign','-',bundle)
run('codesign','--verify','--strict',bundle)
print(bundle)
if '--install' in sys.argv:
    dest=Path.home()/'Library/Application Support/Adobe/Common/Plug-ins/7.0/MediaCore/GlyphFlow.plugin'
    dest.parent.mkdir(parents=True,exist_ok=True)
    if dest.exists():
        backup=base/'.backup'/datetime.datetime.now().strftime('%Y%m%d-%H%M%S')
        backup.mkdir(parents=True)
        shutil.move(dest,backup/dest.name)
    shutil.copytree(bundle,dest)
    run('codesign','--verify','--strict',dest)
    print(dest)
