"""Check out the modern Windows cores with their upstream submodules for development."""
import argparse
import json
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser()
parser.add_argument('directory', type=Path)
parser.add_argument('--core', choices=json.loads((root/'cores/modern-sources.json').read_text()).keys())
args = parser.parse_args()
args.directory.mkdir(parents=True, exist_ok=True)
for core, info in json.loads((root/'cores/modern-sources.json').read_text()).items():
    if args.core and args.core != core:
        continue
    dest = args.directory / core
    if dest.exists():
        raise SystemExit(f'Use an empty destination for {core}: {dest}')
    subprocess.run(['git', 'clone','--filter=blob:none','--no-checkout',
                    'https://github.com/'+info['repository']+'.git',str(dest)], check=True)
    subprocess.run(['git','checkout','--detach',info['commit']], cwd=dest, check=True)
    subprocess.run(['git','submodule','update','--init','--recursive'], cwd=dest, check=True)
