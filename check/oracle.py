"""Small independent checks. Run from the case root."""
import itertools


def exact(n):
    if n == 1:
        return {0}
    vertices = range(1, n)
    layer = {(1 << i, i): 1 for i in vertices}
    for size in range(2, n):
        out = {}
        for subset in itertools.combinations(vertices, size):
            mask = sum(1 << x for x in subset)
            for x in subset:
                rem = mask ^ (1 << x)
                bits = 0
                for y in subset:
                    if y != x:
                        bits |= layer[rem, y] << (x*y*(x+y)//2)
                out[mask, x] = bits
        layer = out
    bits = 0
    for v in layer.values():
        bits |= v
    return {i for i in range(bits.bit_length()) if bits >> i & 1}


def brute(n):
    scores = set()
    for tail in itertools.permutations(range(1, n)):
        scores.add(sum((x+y)**3 for x, y in zip((0,)+tail, tail+(0,))))
    return scores
