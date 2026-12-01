#!/usr/bin/env python3
"""Build the patched PCSX-ReARMed from the included verified source archive."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tarfile

root = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser()
parser.add_argument('--target', choices=['native', 'windows'], default='native')
parser.add_argument('--zig', default=shutil.which('zig'))
parser.add_argument('--jobs', type=int, default=3)
args = parser.parse_args()
if args.target == 'windows' and not args.zig:
    parser.error('--zig is required for Windows')
recipe = json.loads((root / 'cores/ps1-build.json').read_text())
archive = root / 'licenses/modern-sources' / recipe['archive']
if hashlib.sha256(archive.read_bytes()).hexdigest() != recipe['archive_sha256']:
    raise SystemExit('Source archive checksum mismatch')
build = root / 'build/ps1' / args.target
build.mkdir(parents=True, exist_ok=True)
if not (build / 'source').exists():
    staging = build / 'extract'
    staging.mkdir(exist_ok=True)
    with tarfile.open(archive) as stream:
        stream.extractall(staging, filter='data')
    folders = [p for p in staging.iterdir() if p.is_dir()]
    if len(folders) != 1:
        raise SystemExit('Unexpected source archive layout')
    folders[0].rename(build / 'source')
source = build / 'source'
for edit in recipe['files']:
    file = source / edit['file']
    digest = hashlib.sha256(file.read_bytes()).hexdigest()
    if digest not in (edit['before_sha256'], edit['after_sha256']):
        raise SystemExit('Source mismatch for ' + edit['file'])
    if digest != edit['after_sha256']:
        file.write_text(edit['content'], newline='\n')
destination = root / 'cores' / ('pcsx_rearmed_libretro.dll' if args.target == 'windows' else 'pcsx_rearmed_libretro.so')
command = ['make', '-f', 'Makefile.libretro', '-j' + str(max(1, args.jobs)),
           'platform=' + ('win' if args.target == 'windows' else 'unix'),
           'USE_LIBRETRO_VFS=1', 'HAVE_PHYSICAL_CDROM=0', 'BUILTIN_GPU=neon',
           'TARGET=' + str(destination), 'GIT_VERSION=' + recipe['version']]
if args.target == 'windows':
    zig = str(Path(shutil.which(args.zig) or args.zig).resolve())
    command.extend(['CC="' + zig + '" cc -target x86_64-windows-gnu',
                    'CXX="' + zig + '" c++ -target x86_64-windows-gnu',
                    'AR="' + zig + '" ar'])
subprocess.run(command, cwd=source, check=True)
print('Built', destination)
