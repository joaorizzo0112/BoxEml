#!/usr/bin/env python3
"""Build the bundled libretro cores from their exact, verified source archives."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser()
parser.add_argument('--target', choices=['native', 'windows'], default='native')
parser.add_argument('--zig', type=Path)
parser.add_argument('--jobs', type=int, default=3)
parser.add_argument('--core')
args = parser.parse_args()
if args.target == 'windows' and not args.zig:
    parser.error('--zig is required for Windows cross-compilation')
lock = json.loads((ROOT / 'cores/source-lock.json').read_text())
if args.core and args.core not in lock:
    parser.error('Unknown core')
for name, record in lock.items():
    if args.core and args.core != name:
        continue
    archive = ROOT / 'licenses/core-sources' / record['archive']
    if hashlib.sha256(archive.read_bytes()).hexdigest() != record['source_sha256']:
        raise SystemExit(f'Source checksum mismatch: {name}')
    build = ROOT / 'build/cores' / args.target / name
    build.mkdir(parents=True, exist_ok=True)
    marker = build / 'source-sha256.txt'
    if not marker.exists():
        with tarfile.open(archive) as stream:
            for entry in stream.getmembers():
                if Path(entry.name).is_absolute() or '..' in Path(entry.name).parts:
                    raise SystemExit('Invalid source path')
            stream.extractall(build, filter='data')
        marker.write_text(record['source_sha256'])
    elif marker.read_text() != record['source_sha256']:
        raise SystemExit('Use a new build directory for a different source version')
    source = next(path for path in build.iterdir() if path.is_dir()) / record['workdir']
    if name in ('stella2014', 'prosystem') and args.target == 'windows':
        file = source / ('libretro.cxx' if name == 'stella2014' else 'core/libretro.c')
        original = file.read_text()
        patched = original.replace('#ifndef _MSC_VER\n#include <sched.h>',
                                   '#if !defined(_MSC_VER) && !defined(_WIN32)\n#include <sched.h>')
        if original != patched:
            file.write_text(patched)
    # Zig 0.13's Clang requires the explicit EVEX512 target feature for these
    # function-local AVX512 intrinsics. Runtime CPU dispatch remains upstream.
    if name == 'snes9x' and args.target == 'windows':
        for filename, old, new in [
            ('encoding_crc32.c', '"avx512f,avx512bw,avx512vl,vpclmulqdq,pclmul"',
             '"avx512f,avx512bw,avx512vl,vpclmulqdq,pclmul,evex512"'),
            ('encoding_deflate.c', 'RD_TARGET("avx512f,avx512bw")',
             'RD_TARGET("avx512f,avx512bw,evex512")'),
        ]:
            file = source / 'libretro-common/encodings' / filename
            original = file.read_text()
            patched = original.replace(old, new)
            if original != patched:
                file.write_text(patched)
    extension = '.dll' if args.target == 'windows' else '.so'
    destination = ROOT / 'cores' / (name + '_libretro' + extension)
    command = ['make', '-f', record['makefile'], '-j', str(max(1, args.jobs)),
               'platform=' + ('win' if args.target == 'windows' else 'unix'),
               'TARGET=' + str(destination), 'GIT_VERSION=' + record['commit'][:12],
               'HAVE_ZLIB=0', 'HAVE_CDROM=0']
    if args.target == 'windows':
        zig = str(args.zig.resolve())
        command += ['CC=' + zig + ' cc -target x86_64-windows-gnu',
                    'CXX=' + zig + ' c++ -target x86_64-windows-gnu',
                    'AR=' + zig + ' ar',
                    'SHARED=-shared -static-libgcc -static-libstdc++']
    else:
        command += ['CC=gcc', 'CXX=g++', 'AR=ar']
    print(f'Building {name} for {args.target}', flush=True)
    subprocess.run(command, cwd=source, check=True)
    if not destination.is_file():
        raise SystemExit(f'Build did not produce {destination.name}')
    print(f'Built {destination.name}: {hashlib.sha256(destination.read_bytes()).hexdigest()}', flush=True)
