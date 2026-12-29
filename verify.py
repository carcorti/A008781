"""Verify a clean A008781 distribution. All builds and receipt extraction are temporary."""
import argparse
import gzip
import hashlib
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
if not __debug__:
    raise SystemExit('Use Python without optimization')


def inventory():
    manifest = ROOT/'checks.sha256'
    if manifest.is_symlink() or not manifest.is_file():
        raise SystemExit('Missing or unsafe manifest')
    expected = {}
    for line in manifest.read_text('ascii').splitlines():
        m = re.fullmatch(r'([a-f0-9]{64})  ([A-Za-z0-9_./-]+)', line)
        if not m or m[2] in expected:
            raise SystemExit('Malformed or duplicate manifest entry')
        expected[m[2]] = m[1]
    actual = set()
    for entry in ROOT.iterdir():
        if entry.name == '.git' and entry.is_dir() and not entry.is_symlink():
            continue
        for p in (entry, *entry.rglob('*')) if entry.is_dir() and not entry.is_symlink() else (entry,):
            if p.is_symlink() or not (p.is_dir() or p.is_file()):
                raise SystemExit(f'Invalid entry {p}')
            if p.is_file() and p != manifest:
                actual.add(p.relative_to(ROOT).as_posix())
    diff = actual ^ expected.keys()
    if diff:
        raise SystemExit(f'Inventory mismatch {sorted(diff)}')
    for name in sorted(actual):
        if hashlib.sha256((ROOT/name).read_bytes()).hexdigest() != expected[name]:
            raise SystemExit(f'Checksum mismatch {name}')
    print('PASS inventory and checksums', len(actual), flush=True)


def reproduce(work, limit):
    # Fresh builds can have different executable IDs and hence different checksums.
    # Compare every scientific field including the full lower mask.
    for n in range(1, limit+1):
        output = subprocess.check_output(['src/a008781','probe',str(n)], cwd=work)
        assert output.startswith(b'PROBE A008781 ') and output.count(b'\n') == 1
        new = output.removeprefix(b'PROBE ').split(b' ')
        old = (work/f'runs/{n:03}.dat').read_bytes().split(b' ')
        assert len(new) == 10 and new[2:9] == old[2:9], n
    print('PASS fresh producer 1..'+str(limit), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--extended', action='store_true', help='also run the Python cross-checks')
    parser.add_argument('--reproduce', type=int, default=0, metavar='N',
                        help='also recalculate the first N terms (1..128)')
    args = parser.parse_args()
    if not 0 <= args.reproduce <= 128:
        parser.error('N outside supported range')
    inventory()
    with tempfile.TemporaryDirectory(prefix='circle-') as name:
        work = Path(name)
        for folder in ('src','check','data','runs','paper'):
            shutil.copytree(ROOT/folder, work/folder)
        raw = gzip.decompress((work/'runs/receipts.gz').read_bytes())
        receipts = raw.splitlines(keepends=True)
        assert len(raw) == 313736 and len(receipts) == 128
        for n, line in enumerate(receipts, 1):
            with (work/f'runs/{n:03}.dat').open('xb') as f:
                f.write(line)
        subprocess.run(['make','-C','src','check'], cwd=work, check=True)
        python = [sys.executable,'-E','-s','-B']
        subprocess.run(python+['check/tables.py'], cwd=work, check=True)
        subprocess.run(python+['check/campaign.py']+(['--extended'] if args.extended else []),
                       cwd=work, check=True)
        if args.reproduce:
            reproduce(work, args.reproduce)
    print('A008781 verification PASS')


if __name__ == '__main__':
    main()
