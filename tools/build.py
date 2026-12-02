#!/usr/bin/env python3
"""Build the desktop app. Source dependencies and SDL2 Windows runtime are vendored."""
import argparse
import concurrent.futures
import os
from pathlib import Path
import shutil
import subprocess

ROOT=Path(__file__).resolve().parent.parent
parser=argparse.ArgumentParser()
parser.add_argument('--target',choices=['native','windows'],default='native')
parser.add_argument('--zig',default=shutil.which('zig'))
parser.add_argument('--jobs',type=int,default=2)
parser.add_argument('--demo',action='store_true')
parser.add_argument('--version',default=os.environ.get('BOXEML_VERSION'))
args=parser.parse_args()
win=args.target=='windows'
out=ROOT/'build'/args.target
out.mkdir(parents=True,exist_ok=True)
if win and not args.zig:raise SystemExit('Use --zig /path/to/zig to cross-compile for Windows.')
cxx=[args.zig,'c++','-target','x86_64-windows-gnu'] if win else [os.environ.get('CXX','g++')]
cc=[args.zig,'cc','-target','x86_64-windows-gnu'] if win else [os.environ.get('CC','gcc')]
includes=[ROOT/'src',ROOT/'third_party',ROOT/'third_party/imgui',ROOT/'third_party/SDL2/include',ROOT/'third_party/rcheevos/include']
common=['-O2','-DNDEBUG','-DSDL_MAIN_HANDLED','-DRC_CLIENT_SUPPORTS_HASH','-DNOMINMAX']+['-I'+str(p) for p in includes]
if args.version:
    common.append('-DBOXEML_VERSION="%s"' % args.version)
sources=[ROOT/'src'/f for f in ['storage.cpp','experience.cpp','experience_ui.cpp','backup.cpp','graphics.cpp','graphics_ui.cpp','pad.cpp','pad_panel.cpp','media.cpp','engine.cpp','firmware.cpp','ps1_media.cpp','loading.cpp','session_guard.cpp','engine_install.cpp','engine_ui.cpp','systems.cpp','library_tools.cpp','core.cpp','core_vfs.cpp','legacy_state.cpp','gl_video.cpp','app.cpp','chrome.cpp','features.cpp','workbench.cpp','presentation.cpp','network.cpp','achievements.cpp','main.cpp']]
sources += [ROOT/'third_party/imgui'/f for f in ['imgui.cpp','imgui_draw.cpp','imgui_tables.cpp','imgui_widgets.cpp','backends/imgui_impl_sdl2.cpp','backends/imgui_impl_sdlrenderer2.cpp']]
sources += [ROOT/'third_party/miniz'/f for f in ['miniz.c','miniz_tdef.c','miniz_tinfl.c','miniz_zip.c']]
sources += list((ROOT/'third_party/rcheevos/src/rcheevos').glob('*.c'))+list((ROOT/'third_party/rcheevos/src/rhash').glob('*.c'))
sources += [ROOT/'third_party/rcheevos/src'/f for f in ['rc_client.c','rc_libretro.c','rc_compat.c','rc_util.c','rc_version.c','rapi/rc_api_common.c','rapi/rc_api_runtime.c','rapi/rc_api_info.c','rapi/rc_api_user.c']]
def compile_one(src):
    obj=out/(src.relative_to(ROOT).as_posix().replace('/','_')+'.o')
    dependencies = [src]
    if 'third_party' not in src.parts:
        dependencies.extend((ROOT / 'src').glob('*.hpp'))
    if src.name == 'firmware.cpp':
        dependencies.append(ROOT / 'src/firmware_catalog.inc')
    if not obj.exists() or obj.stat().st_mtime < max(p.stat().st_mtime for p in dependencies):
        compiler=cc if src.suffix=='.c' else cxx
        cmd=compiler+common+([] if src.suffix=='.c' else ['-std=c++17'])+['-c',str(src),'-o',str(obj)]
        subprocess.run(cmd,check=True)
        print('Compiled',src.name,flush=True)
    return obj
with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:objects=list(pool.map(compile_one,sources))
exe=ROOT/('BoxEml.exe' if win else 'BoxEml-Linux')
if win:
    resource=out/'app.res'
    subprocess.run([args.zig,'rc','/fo',str(resource),'app.rc'],cwd=ROOT/'assets',check=True)
    objects.append(resource)
link=[str(ROOT/'third_party/SDL2/lib/libSDL2.dll.a'),'-lcomdlg32','-lshell32','-lole32','-luuid','-lwinhttp','-lcrypt32','-Wl,--subsystem,windows'] if win else ['-l:libSDL2-2.0.so.0','-Wl,-rpath,$ORIGIN','-ldl','-lcurl','-pthread']
subprocess.run(cxx+[str(p) for p in objects]+link+['-o',str(exe)],check=True)
if win:
    # Keep the runtime DLL next to the executable so the build runs out of the box.
    dll=ROOT/'third_party/SDL2/bin/SDL2.dll'
    if dll.exists():
        shutil.copy2(dll,ROOT/'SDL2.dll')
        print('Copied',dll.name)
if args.demo:
    if not args.zig:raise SystemExit('Building the GBA homebrew requires --zig. The prebuilt ROM is included.')
    elf=out/'NeonField.elf'
    cmd=[args.zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-Oz','-ffreestanding','-fno-builtin','-nostdlib','-Wl,-T,'+str(ROOT/'tools/gba.ld'),str(ROOT/'tools/gba-start.s'),str(ROOT/'tools/demo.c'),'-o',str(elf)]
    subprocess.run(cmd,check=True)
    subprocess.run([args.zig,'objcopy','-O','binary',str(elf),str(ROOT/'assets/NeonField.gba')],check=True)
    data=bytearray((ROOT/'assets/NeonField.gba').read_bytes());data[0xBD]=(-sum(data[0xA0:0xBD])-0x19)&255
    (ROOT/'assets/NeonField.gba').write_bytes(data)
print('Built',exe)
