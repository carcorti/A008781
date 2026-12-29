"""Small differential test using saturated future vertices and path endpoints."""
from itertools import combinations


def join(full, mates, x, y, remaining):
    if y in full:
        return None
    d = dict(mates)
    a, b = d.pop(x, x), d.pop(y, y)
    full = full.union(i for i in (x, y) if i in mates)
    if a == y:
        if d or full != remaining:
            return None
    else:
        d[a], d[b] = b, a
    return full, d


def solve(n, width):
    m = n-1
    level = [min(x, m-x) for x in range(n)]
    order = sorted(range(n), key=lambda x: (level[x], -x))
    cap = 2*width
    mask = (1 << cap)-1
    layer = {(frozenset(), ()): 1}
    remaining = set(order)
    for k, x in enumerate(order):
        out = {}
        fee = {}
        for y in order[k+1:]:
            z = x+y
            c = (z**3-m**3-(3*m*m+1)*(z-m))//3 - m*abs(level[x]-level[y])
            assert c >= 0
            if c < cap:
                fee[y] = c
        for (used, pairs), bits in layer.items():
            mates = dict(pairs)
            degree = 2 if x in used else int(x in mates)
            for edges in combinations(fee, 2-degree):
                delta = sum(fee[y] for y in edges)
                if delta >= cap:
                    continue
                full, d = used, mates
                for y in edges:
                    joined = join(full, d, x, y, remaining)
                    if joined is None:
                        break
                    full, d = joined
                else:
                    assert x in full
                    full = full - {x}
                    if k < m and level[x] != level[order[k+1]]:
                        delta += m*(2*len(full)+len(d)-2)
                    assert delta >= 0
                    if delta < cap and (v := (bits << delta) & mask):
                        key = full, tuple(sorted(d.items()))
                        out[key] = out.get(key, 0) | v
        layer = out
        remaining.remove(x)
    (bits,) = layer.values()
    assert not bits & (mask//3*2)
    return ''.join(str(bits >> (2*i) & 1) for i in range(width))
