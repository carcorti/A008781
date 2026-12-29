"""Read-only cross-checks of the final manuscript."""
from itertools import permutations
from pathlib import Path
import re
import hashlib

if not __debug__: raise RuntimeError('Assertions required')
tex=Path('paper/A008781_v3.tex').read_text()
print('TeX',hashlib.sha256(tex.encode()).hexdigest())
rows=[list(map(int,re.findall(r'\d+',x))) for x in tex.splitlines() if re.match(r'^\d+ & ',x)]
assert len(rows)==43 and all(len(r)==8 for r in rows[:32])
table=[(r[j],r[j+1]) for j in range(0,8,2) for r in rows[:32]]
assert [n for n,_ in table]==list(range(1,129))
assert ''.join(f'{n} {a}\n' for n,a in table)+'\n'==Path('data/b008781.txt').read_text()
log=Path('runs/run.log').read_text()
assert table==[tuple(map(int,m)) for m in re.findall(r'^(\d+) (\d+)$',log,re.M)]
def U(a):return sum(x*y*(x+y)//2 for x,y in zip(a,a[1:]))
for m in range(2,10):
    support=sorted(U(a) for a in permutations(range(1,m+1)))
    assert support.count(support[0])==2
    assert len(set(support))==table[m][1]
    if m>=4:
        assert sorted(set(support))[:3]==[support[0]+x for x in (0,m-1,m+1)]
    if m==5:assert set(range(9))-{180-x for x in support}=={1,2,4,6,8}
for a,r in zip([(1,3,5,4,2),(1,2,4,5,3),(1,4,5,3,2),(1,3,4,5,2)],[0,3,5,7]):
    assert str(a).replace(' ','') in tex and U(a)==180-r and abs(a.index(4)-a.index(5))==1
for n,count in table:
    m=n-1
    H=m*(m-1)**2*(m+4)//4
    L=(n*m**3+6*m*(m//2)-2*(n*m//2)**2)//6
    row=Path(f'runs/{n:03}.dat').read_text().split()
    assert list(map(int,row[2:6]))==[n,L,H,count]
    if m>=4:
        a=[m-i if i%2 else i for i in range(1,m//2+1)]
        a+=[i if i%2 else m-i for i in range((m-1)//2,0,-1)]+[m]
        b=a[:-2][::-1]+a[-2:]
        c=[m-x for x in [0]+b]+[m]
        assert [U(a),U(b),U(c)]==[L,L+m-1,L+m+1]
    if n>=16:
        mask=row[8]
        assert [i for i in range(m+2) if mask[i]=='1']==[0,m-1,m+1]
        assert H-L+1-5-mask.count('0')==count
        if n in [16,17,18,26,41,61,81,101,123,124,128]:
            assert [n,L,H,int(row[7]),len(mask),mask.count('0'),mask.rfind('0')] in rows[32:]
metrics=[tuple(map(int,m)) for m in re.findall(r'^n=(\d+) L=\d+ H=\d+ W=(\d+) seeds=\d+ peak_keys=(\d+) attempts=(\d+)',log,re.M)]
assert len(metrics)==128 and sum(a for n,w,k,a in metrics)==1433624802
assert max((a,n) for n,w,k,a in metrics)==(58926212,124)
assert max((k,n) for n,w,k,a in metrics)==(37798,123)
assert min(w for n,w,k,a in metrics[15:])==286 and max(w for n,w,k,a in metrics)==5843
assert 'maxrss_KiB=456084' in log and 'END 0 249.410427 128' in log
assert set(re.findall(r'\\bibitem\{(.*?)\}',tex))==set(','.join(re.findall(r'\\cite(?:\[[^\]]*\])?\{(.*?)\}',tex)).split(','))
print('PASS 128 rows, 11 diagnostic rows, extrema and construction, telemetry, citations')
print('PASS direct minima through n=10, insertion witnesses, 113 first-excess masks')
for m in range(3,128):
    n=m+1
    gain=lambda x,y: U([x,m,y])-U([x,y])
    best=sorted((gain(x,y),x,y) for y in range(m) for x in range(y))
    assert best[-1]==(m**3-4*m+3,m-2,m-1)
    assert best[-2]==(best[-1][0]-(2*m-3),m-3,m-1)
    if n>=7:
        prod=lambda a:sum(x*y for x,y in zip(a,a[1:]))
        a=[m-i if i%2 else i for i in range(1,m//2+1)]
        a+=[i if i%2 else m-i for i in range((m-1)//2,0,-1)]+[m]
        e=list(range(2,n,2))+list(range(m if m%2 else m-1,0,-2))
        assert prod(e)==2+sum(j*j-2 for j in range(3,n))
        assert 2*prod(a)==n*m*m+2*(m//2)-2*sum(j*j for j in range(n))
        assert 6*(prod(e)-prod(a)+1)==n**3-16*n+(27 if n%2 else 30)
assert U([2,3,4,1])==67 and {U(a) for a in permutations([1,2,3])}=={9,18,21}
print('PASS allowed insertion pairs m=3..127, threshold example, quadratic spans n=7..128')
