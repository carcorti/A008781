"""Generate a transient minimum-charge instrumentation of the exact key loop.
No closure and no support, only sizing. Supply an empty scratch output path."""
import re
import sys
from pathlib import Path
src = Path('src/a008781.c').read_text()
rows = re.findall(r'^n=(\d+) L=\d+ H=\d+ W=(\d+)', Path('coverage.log').read_text(), re.M)
if [int(n) for n,_ in rows] != list(range(16,129)):
    raise ValueError('incomplete coverage')
a = src.index('static void fringe(')
b = src.index('static Word *solve(')
s = src[:b].replace('const int bits=2*width,z=words(bits);','const int bits=2*width,z=1;')
s = s.replace('mark(get(&cur,rest,0,z)->bits,0);','get(&cur,rest,0,z)->bits[0]=1;')
s = s.replace('if(!nr && u==y && v==y)merge(result,z,s->bits,z,shift);','(void)result;')
s = s[:s.index('                int w=0;',a)] + '''
                Word q=s->bits[0]+(Word)shift;
                if(q>(Word)bits)continue;
                Node *d=get(&next,key,nr+1,z);
                if(!d->bits[0] || q<d->bits[0])d->bits[0]=q;
            }
        }
        release(&cur);cur=next;
    }
    release(&cur);
}
int main(void){
    int widths[]={'''+','.join(w for n,w in rows)+'''};
    start=heartbeat=now();
    for(int n=16;n<=128;n++){
        init(n);width=widths[n-16];
        fringe(NULL);
        printf("%d %d %zu %"PRIu64" %zu\\n",n,width,keys,attempts,peak);
        fflush(stdout);
    }
}
'''
with open(sys.argv[1],'x') as out:
    out.write(s)
