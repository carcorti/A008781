"""Independent witness replay on selected campaign rows. No solver invocation."""
from pathlib import Path
import sys


def band(order, radius, cap=None):
    # Absolute used-label sets. At a fixed depth a label must be placed
    # immediately if it has reached its latest possible position.
    m = len(order)
    assert sorted(order) == list(range(1, m+1))
    states = {(0, 0): (0, 1)}
    for k in range(m):
        new = {}
        window = order[max(0,k-radius):k+radius+1]
        for (used,x),(base,bits) in states.items():
            must = k>=radius and not (used >> window[0] & 1)
            for y in window[:1] if must else window:
                if used >> y & 1:
                    continue
                z=x+y
                add = x*y*z//2 if cap is None else (z**3-m**3-(3*m*m+1)*(z-m))//3
                start = base+add
                if cap is not None and start>cap:
                    continue
                key = (used | (1<<y),y)
                old,a = new.get(key,(start,0))
                low=min(old,start)
                b = (bits << (start-low)) | (a << (old-low))
                if cap is not None and b.bit_length()+low > cap+1:
                    b &= (1<<(cap+1-low))-1
                if b:
                    new[key] = low,b
        states=new
    out=0
    for (used,x),(base,bits) in states.items():
        assert used==(2<<m)-2
        if cap is None:
            out |= bits<<base
        else:
            last=(x**3-m**3-(3*m*m+1)*(x-m))//3
            if base+last<=cap:
                out |= bits<<(base+last)
    if cap is None:
        return out
    out=(out & ((1<<(cap+1))-1)) >> (2*m*(m//2))
    seq=bin(out)[2:][::-1]
    assert '1' not in seq[1::2]
    return int(seq[::2][::-1],2)


def replay(n):
    fields=Path(f'runs/{n:03}.dat').read_text().split()
    lo,hi,count,w,seeds=map(int,fields[3:8])
    m=n-1
    low=[m-i if i%2 else i for i in range(1,m//2+1)]
    low += [i if i%2 else m-i for i in range((m-1)//2,0,-1)] + [m]
    high=sorted(range(1,n),key=lambda x: -x if x%2 else x-2*n)
    # Replay the same families in reverse order without early stopping.
    bridges=[low[:k] for k in [4,8,12,16,20,2,6,10,14,18] if k<=m]
    bridges += [[k,1,k-1] for k in range(60,n,3)] + [low[:k] for k in range(1,n)]
    assert 3<=seeds<=len(bridges)+3
    union=band(low,5,2*m*(m//2+130))<<lo
    for prefix in reversed(bridges[:seeds-3]):
        union |= band(prefix+[x for x in high if x not in prefix],2)
    union |= band(high,3) | band(low,3)
    assert union.bit_length()<=hi+1 and not union & ((1<<lo)-1)
    gaps=(~(union>>lo)) & ((1<<(hi-1999-lo+1))-1)
    assert gaps.bit_length()==w
    assert (union>>lo) & ((1<<w)-1) & ~int(fields[8][::-1],2)==0
    print('PASS middle',n,w,seeds,flush=True)


if __name__=='__main__':
    if not __debug__: raise RuntimeError('Assertions required')
    for n in map(int,sys.argv[1:]): replay(n)
