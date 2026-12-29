"""Portable receipt audit and bounded replays for A008781. Called by verify.py."""
from hashlib import sha256
from pathlib import Path
import re
import sys

from oracle import exact, brute
from paths import solve
from middle import replay

if not __debug__:
    raise RuntimeError("Enable assertions")


def fnv(b):
    h = 0xcbf29ce484222325
    for x in b:
        h = ((h ^ x) * 0x100000001b3) & 0xffffffffffffffff
    return '%016x' % h


def weight(x, y):
    return x*y*(x+y)//2


holes = {1, 2, 4, 6, 8}


def fixed_edge():
    """Path from 11 through all of 0..9 to 10, closed by the required edge."""
    layer = {(1 << i, i): {weight(11, i)} for i in range(10)}
    for _ in range(9):
        nxt = {}
        for (used, x), support in layer.items():
            for y in range(10):
                if not used >> y & 1:
                    nxt.setdefault((used | 1 << y, y), set()).update(
                        s + weight(x, y) for s in support)
        layer = nxt
    base = {s + weight(x, 10) + weight(10, 11)
            for (_, x), support in layer.items() for s in support}
    assert max(base) == 4125 and {j for j in range(2000) if 4125-j not in base} == holes


def audit(extended):
    log = Path('runs/run.log').read_text().splitlines()
    rows = [x for x in log if re.fullmatch(r'\d+ \d+', x)]
    metrics = [dict(t.split('=') for t in x.split()) for x in log
               if x.startswith('n=') and ' L=' in x]
    sizing = [list(map(int, x.split())) for x in Path('runs/count.tsv').read_text().splitlines()]
    assert len(rows) == len(metrics) == 128 and len(sizing) == 113
    assert log[-3].startswith('COMPLETE target=128 committed=128 ')
    assert not any(x.startswith(('ERROR', 'PARTIAL')) for x in log)
    data = ('\n'.join(rows)+'\n\n').encode()
    assert data == Path('data/b008781.txt').read_bytes()
    prefix = ('\n'.join(rows[:15])+'\n\n').encode()
    assert sha256(prefix).hexdigest() == '17737fb3bd75fcd6ce2fbc1c3cabddab2864d016462047430acffa188b8e401d'
    listing = []
    diagnostics = []
    H = 0
    for n, (row, q) in enumerate(zip(rows, metrics, strict=True), 1):
        m = n-1
        if m >= 2:
            H += weight(m,m-1) + weight(m,m-2) - weight(m-1,m-2)
        L, rem = divmod(n*m**3 + 6*m*(m//2) - 2*(n*m//2)**2, 6)
        assert rem == 0
        f = Path(f'runs/{n:03}.dat')
        raw = f.read_bytes()
        listing.append(f'{sha256(raw).hexdigest()}  {f.name}\n')
        tag, exe, i, l, h, c, w, p, mask, tail = raw.decode('ascii').split(' ')
        c, w, p = map(int, (c, w, p))
        body = f'A008781 a88bd68adc2e8c36 {n} {L} {H} {c} {w} {p} {mask}'.encode()
        assert raw == body + b' ' + fnv(body).encode() + b'\n'
        assert row == f'{n} {c}'
        assert [int(q[k]) for k in ('n','L','H','W','seeds','committed')] == [n,L,H,w,p,n]
        if n <= 15:
            assert not mask and p == w == 0
        else:
            assert [n,w,int(q['peak_keys']),int(q['attempts'])] == sizing[n-16][:4]
            assert 0 < w <= 130*m and 3 <= p <= 512 and L+w <= H-1999
            assert len(mask) == w and mask[0] == '1' and set(mask) <= {'0','1'}
            z = mask.count('0')
            assert c == H-L+1-len(holes)-z
            diagnostics.append(f"{n} {L} {H} {p} {w} {z} {mask.rfind('0')}")
            if extended and n in (16,17,26,41,71):
                assert solve(n,w+8) == mask+'1'*8
                print('PASS alternate lower mask and next eight positions', n, flush=True)
        if extended and n <= 18:
            values = exact(n)
            assert (len(values), min(values), max(values)) == (c,L,H)
            if n <= 10:
                assert brute(n) == {2*(n*m//2)**2+6*x for x in values}
            if n == 6:
                assert {j for j in range(9) if H-j not in values} == holes
            if n >= 16:
                assert values == ({L+j for j,b in enumerate(mask) if b == '1'} |
                                  (set(range(L+w,H+1)) - {H-j for j in holes}))
    root = sha256(''.join(listing).encode()).hexdigest()
    assert log[-1] == 'END 0 249.410427 128 '+root
    a = Path('data/a008781.txt').read_bytes()
    header = b''.join(x for x in a.splitlines(True) if x.startswith(b'#'))
    assert a == header + ('\n'.join(diagnostics)+'\n\n').encode('ascii')
    print('PASS 128 receipts and terms, 113 diagnostic rows and sizing comparisons')
    if extended:
        fixed_edge()
        print('PASS direct cubes 1..10, unrestricted 1..18 and both upper bases')
        for n in (16,17,26,41,64,101,128):
            replay(n)


if __name__ == '__main__':
    audit(sys.argv[1:] == ['--extended'])
