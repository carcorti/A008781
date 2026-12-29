/* A008781. Linux, serial C17. See strategy_A008781.md for proofs.
 * U is the sum of xy(x+y)/2 over cycle edges, S=6U+2(sum x)^2.
 * Receipts are local, single-writer, with accidental damage detection.
 * No external verifier, randomness, or empirical exclusion of weights. */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

typedef uint64_t Word;
typedef unsigned char Byte;
enum { MAXN=128, TOP=1999, MAXW=130*127, CAP=65536 };
_Static_assert(sizeof(size_t)>=8 && INT_MAX>=2147483647,"requires LP64");
static const int known[]={0,1,1,1,3,12,46,163,405,770,1252,1921,2816,3977,5464,7313};
static int m, L, H, width, seeds, committed;
/* A failed directory scan cannot establish the durable prefix. */
static bool scanning;
static int low[MAXN], high[MAXN];
static size_t live, peak, budget, keys;
static Word attempts;
static double start, heartbeat;
static volatile sig_atomic_t stopped;
static void interrupt(int sig){ (void)sig; stopped=1; }
static void need(bool ok,const char *why){
    if(!ok){
        if(scanning)fprintf(stderr,"ERROR %s committed=unknown validated=%d\n",why,committed);
        else fprintf(stderr,"ERROR %s committed=%d\n",why,committed);
        exit(1);
    }
}
static double now(void){
    struct timespec t;
    need(!clock_gettime(CLOCK_MONOTONIC,&t),"clock");
    return (double)t.tv_sec+(double)t.tv_nsec*1e-9;
}
static long rss(void){
    struct rusage u;
    need(!getrusage(RUSAGE_SELF,&u),"RSS");
    return u.ru_maxrss;
}
static void tick(const char *phase,int position){
    double t=now();
    if(stopped || t-start>=3300){
        if(scanning)fprintf(stderr,"PARTIAL committed=unknown phase=preflight\n");
        else fprintf(stderr,"PARTIAL committed=%d unfinished=%d phase=%s\n",committed,m+1,phase);
        exit(2);
    }
    if(t-heartbeat>=5){
        fprintf(stderr,"n=%d phase=%s step=%d seeds=%d %s=%d peak_keys=%zu attempts=%"PRIu64" committed=%d elapsed=%.1f rss_KiB=%ld\n",
                m+1,phase,position,seeds,!strcmp(phase,"witness")?"provisional_span":"width",width,keys,attempts,committed,t-start,rss());
        heartbeat=t;
    }
}
static void *alloc(size_t count,size_t size){
    need(size && count && count<=(budget-live)/size,"allocation budget");
    size_t bytes=count*size;
    size_t *p=calloc(1,sizeof *p+bytes);
    need(p!=NULL,"out of memory");
    *p=bytes; live+=bytes;
    if(live>peak)peak=live;
    return p+1;
}
static void drop(void *ptr){
    if(ptr){size_t *p=(size_t *)ptr-1;live-=*p;free(p);}
}
static int words(int bits){return (bits+63)/64;}
static bool has(const Word *p,int i){return (p[i/64]>>(i%64))&1U;}
static void mark(Word *p,int i){p[i/64]|=UINT64_C(1)<<(i%64);}
static void trim(Word *p,int bits){
    if(bits%64)p[bits/64]&=(UINT64_C(1)<<(bits%64))-1;
}
/* Nonnegative shift, truncate to destination storage. */
static void merge(Word *dst,int nd,const Word *src,int ns,int shift){
    int q=shift/64, r=shift%64;
    if(q>=nd)return;
    dst+=q; nd-=q;
    if(ns>nd)ns=nd;
    if(!r){for(int i=0;i<ns;i++)dst[i]|=src[i];return;}
    Word carry=0;
    for(int i=0;i<ns;i++){
        Word v=src[i];
        dst[i]|=(v<<r)|carry;
        carry=v>>(64-r);
    }
    if(ns<nd)dst[ns]|=carry;
}
static int weight(int x,int y){return x*y*(x+y)/2;}
static int level(int x){return x<m-x?x:m-x;}
static int cost(int x,int y){
    int d=x+y-m;
    return m*d*d+(d*d*d-d)/3;
}
static int charge(int x,int y){return cost(x,y)-m*abs(level(x)-level(y));}
static int sum_path(const int *a){
    int s=0;
    bool seen[MAXN]={false};
    for(int i=0;i<m;i++){
        int x=a[i];
        need(x>0 && x<=m && !seen[x],"invalid seed");
        seen[x]=true;
        if(i)s+=weight(a[i-1],x);
    }
    return s;
}
static void init(int n){
    need(n>=1 && n<=MAXN && !live,"index or unfreed state");
    m=n-1; width=seeds=0; keys=peak=0; attempts=0;
    int gb=n<=26?1:n<=41?2:n<=61?4:n<=81?8:n<=101?16:32;
    budget=(size_t)gb*750000000;
    int j=0;
    for(int i=2;i<=m;i+=2)high[j++]=i;
    for(int i=m-(m%2==0);i>0;i-=2)high[j++]=i;
    H=sum_path(high);
    j=0;
    for(int i=1;i<=m/2;i++)low[j++]=i%2?m-i:i;
    for(int i=(m-1)/2;i>0;i--)low[j++]=i%2?i:m-i;
    if(m)low[j++]=m;
    L=sum_path(low);
    int64_t t=(int64_t)n*m/2;
    need(6*L+2*t*t==(int64_t)n*m*m*m+6*m*(m/2),"lower bound");
}
/* Exact unrestricted small oracle. For the upper certificate the two
 * fixed endpoints 11,10 flank a permutation of 0..9. */
static Word *full(bool fixed){
    int k=fixed?10:m, z=words(H+1);
    need(k<=14 && (!fixed || m==11),"small DP domain");
    Word *out=alloc((size_t)z,sizeof(Word));
    if(!k){mark(out,0);return out;}
    int end=1<<k;
    Word *d=alloc((size_t)(end*k)*(size_t)z,sizeof(Word));
    for(int s=1;s<end;s++){
        if(!(s%512))tick("subset",s);
        for(int j=0;j<k;j++)if(s&(1<<j)){
            int r=s^(1<<j), y=j+(!fixed);
            Word *p=d+(s*k+j)*z;
            if(!r)mark(p,fixed?weight(11,y):0);
            for(int i=0;i<k;i++)if(r&(1<<i))
                merge(p,z,d+(r*k+i)*z,z,weight(i+(!fixed),y));
            if(s==end-1)merge(out,z,p,z,fixed?weight(y,10)+weight(10,11):0);
        }
    }
    drop(d);return out;
}
static bool hole(int d){return d==1||d==2||d==4||d==6||d==8;}
static void certificates(void){
    for(int i=0;i<2;i++){
        init(i?12:6);
        Word *p=full(i!=0);
        need(H==(i?4125:180),"upper base");
        for(int j=0;j<(i?2000:9);j++)need(has(p,H-j)!=hole(j),"upper certificate");
        drop(p);
    }
}

/* At step k the mask describes occupied seed positions k-b..k+b.
 * Lower positions have expired. The previous last position is implicit
 * in each entry's label. Only real paths create bits in this witness DP. */
typedef struct {int mask,last,base,len; Word *bits;} Span;
static void band(const int *a,int b,bool refine,Word *out){
    (void)sum_path(a);
    seeds++;
    int slots=1<<(2*b+1), cap=refine?2*m*(m/2+130):H;
    int limit=slots*(2*b+2);
    Span *cur=alloc((size_t)limit,sizeof(Span));
    Span *next=alloc((size_t)limit,sizeof(Span));
    int *index=alloc((size_t)slots*MAXN,sizeof(int));
    int nc=1;
    cur[0]=(Span){(1<<b)-1,0,0,1,alloc(1,sizeof(Word))};
    mark(cur[0].bits,0);
    for(int k=0;k<m;k++){
        tick("witness",k);
        int nn=0;
        /* Two passes determine the exact storage span before shifting. */
        for(int pass=0;pass<2;pass++){
            for(int i=0;i<nc;i++){
                Span s=cur[i];
                for(int r=0;r<=2*b;r++){
                    int p=k-b+r;
                    if(p<0||p>=m||(s.mask&(1<<r)))continue;
                    int mask=s.mask|(1<<r);
                    if(!(mask&1))continue;
                    mask>>=1;
                    int y=a[p], base=s.base+(refine?cost(s.last,y):weight(s.last,y));
                    if(base>cap)continue;
                    int *id=index+mask*MAXN+y;
                    if(!*id){
                        need(!pass && nn<limit,"band capacity");
                        next[nn]=(Span){mask,y,base,base,NULL};
                        *id=++nn;
                    }
                    Span *d=next+(*id-1);
                    if(!pass){
                        if(base<d->base)d->base=base;
                        int top=base+s.len-1;
                        if(top>cap)top=cap;
                        if(top>d->len)d->len=top;
                    }else merge(d->bits,words(d->len),s.bits,words(s.len),base-d->base);
                }
            }
            if(!pass)for(int i=0;i<nn;i++){
                Span *d=next+i;
                d->len+=1-d->base;
                d->bits=alloc((size_t)words(d->len),sizeof(Word));
            }
        }
        for(int i=0;i<nn;i++){
            trim(next[i].bits,next[i].len);
            index[next[i].mask*MAXN+next[i].last]=0;
        }
        for(int i=0;i<nc;i++)drop(cur[i].bits);
        Span *tmp=cur;cur=next;next=tmp;nc=nn;
    }
    for(int i=0;i<nc;i++){
        Span s=cur[i];
        if(!refine)merge(out,words(H+1),s.bits,words(s.len),s.base);
        else{
            int base=s.base+cost(s.last,0)-2*m*(m/2);
            for(int j=0;j<s.len && base+j<=260*m;j++)if(has(s.bits,j)){
                need(base+j>=0 && !((base+j)%2),"witness normalization");
                mark(out,L+(base+j)/2);
            }
        }
        drop(s.bits);
    }
    drop(index);drop(cur);drop(next);
}
static int needed(const Word *p){
    for(int i=H-TOP;i>=L;i--)if(!has(p,i))return i-L+1;
    return 0;
}
static void middle(Word *out){
    band(low,3,false,out);band(high,3,false,out);
    width=needed(out);
    for(int pass=0;pass<4 && width>130*m;pass++){
        int first[]={4,2,60,1},step[]={4,4,3,1};
        for(int k=first[pass];k<=m && width>130*m;k+=step[pass]){
            if(pass<2 && k>20)break;
            int a[MAXN],j=0;
            bool used[MAXN]={false};
            if(pass==2){a[j++]=k;a[j++]=1;a[j++]=k-1;}
            else for(int i=0;i<k;i++)a[j++]=low[i];
            for(int i=0;i<j;i++)used[a[i]]=true;
            for(int i=0;i<m;i++)if(!used[high[i]])a[j++]=high[i];
            band(a,2,false,out);width=needed(out);
        }
    }
    need(width<=130*m,"uncovered middle");
    need(L+130*m<=H,"refinement capacity");
    band(low,5,true,out);width=needed(out);
    need(width<=MAXW && L+width<=H-TOP,"seam");
}

/* Each sorted pair links two stubs through processed vertices.
 * The smaller endpoint label is the high byte. Equal pairs retain
 * multiplicity. There are at most 2 min(k,n-k) crossing stubs. */
typedef struct Node {
    struct Node *next;
    Word hash;
    int pairs;
    uint16_t key[64];
    Word bits[];
} Node;
typedef struct {Node **slot;size_t cap,count;} Layer;
static Word digest(Word h,const void *ptr,size_t len){
    const Byte *s=ptr;
    for(size_t i=0;i<len;i++)h=(h^s[i])*UINT64_C(1099511628211);
    return h;
}
#define OFFSET UINT64_C(14695981039346656037)
static void grow(Layer *a){
    size_t cap=a->cap?2*a->cap:256;
    Node **p=alloc(cap,sizeof(Node *));
    for(size_t j=0;j<a->cap;j++){
        Node *s=a->slot[j];
        while(s){
            Node *next=s->next;
            size_t k=s->hash&(cap-1);
            s->next=p[k];p[k]=s;s=next;
        }
    }
    drop(a->slot);a->slot=p;a->cap=cap;
}
static Node *get(Layer *a,const uint16_t *key,int count,int z){
    if(a->count>=a->cap)grow(a);
    size_t bytes=(size_t)count*sizeof(uint16_t);
    Word h=digest(OFFSET,key,bytes);
    size_t k=h&(a->cap-1);
    for(Node *p=a->slot[k];p;p=p->next)
        if(p->hash==h && p->pairs==count && !memcmp(p->key,key,bytes))return p;
    Node *p=alloc(1,sizeof *p+(size_t)z*sizeof(Word));
    p->pairs=count;p->hash=h;memcpy(p->key,key,bytes);
    p->next=a->slot[k];a->slot[k]=p;
    a->count++;
    if(a->count>keys)keys=a->count;
    return p;
}
static void release(Layer *a){
    for(size_t i=0;i<a->cap;i++){
        Node *p=a->slot[i];
        while(p){Node *n=p->next;drop(p);p=n;}
    }
    drop(a->slot);
}
static void fringe(Word *result){
    if(!width)return;
    const int bits=2*width,z=words(bits);
    Layer cur={0};
    uint16_t rest[64]={0},key[64];
    mark(get(&cur,rest,0,z)->bits,0);
    int order[MAXN];
    for(int k=0;k<=m;k++)order[k]=k%2?m-k/2:k/2;
    /* Stop with one remaining vertex. A single pair (y,y) then
       closes at y. Every earlier such closure is impossible. */
    for(int k=0;k<m;k++){
        tick("frontier",k);
        int x=order[k],y=order[k+1],opt[MAXN],fee[MAXN],no=0;
        for(int i=k+1;i<=m;i++){
            int u=order[i],c=charge(x,u);
            need(c>=0,"negative charge");
            if(c<bits){opt[no]=u;fee[no++]=c;}
        }
        Layer next={0};
        for(size_t j=0;j<cur.cap;j++)for(Node *s=cur.slot[j];s;s=s->next){
            int end[2]={0},nin=0,nr=0,deg[MAXN]={0};
            for(int i=0;i<s->pairs;i++){
                int u=s->key[i]>>8,v=s->key[i]&255;
                if(u==x||v==x){
                    need(nin<2,"degree");
                    end[nin++]=u==x?v:u;
                }else{rest[nr++]=s->key[i];deg[u]++;deg[v]++;}
            }
            need(nr<64,"frontier size");
            int cut=level(x)<level(y)?m*2*nr:0;
            for(int i=0;i<(nin==2?1:no);i++)
            for(int t=nin?0:i+1;t<(nin?1:no);t++){
                if(!(++attempts%1048576))tick("frontier",k);
                int shift=cut+(nin<2?fee[i]:0)+(nin?0:fee[t]);
                if(shift>=bits)continue;
                int u=nin?end[0]:opt[t],v=nin==2?end[1]:opt[i];
                if(u>v){int tmp=u;u=v;v=tmp;}
                if(k==m-1){
                    if(!nr && u==y && v==y)merge(result,z,s->bits,z,shift);
                    continue;
                }
                if(u==v||deg[u]>=2||deg[v]>=2)continue;
                uint16_t add=(uint16_t)(u*256+v);
                int r=0;
                while(r<nr && rest[r]<add){key[r]=rest[r];r++;}
                key[r]=add;
                while(r<nr){key[r+1]=rest[r];r++;}
                /* Avoid inserting unreachable keys after a clipped shift. */
                int w=0;
                while(w<z && !s->bits[w])w++;
                if(w==z || 64*w+__builtin_ctzll(s->bits[w])+shift>=bits)continue;
                Node *d=get(&next,key,nr+1,z);
                merge(d->bits,z,s->bits,z,shift);
                trim(d->bits,bits);
            }
        }
        release(&cur);cur=next;
    }
    release(&cur);trim(result,bits);
    need(has(result,0),"minimum absent");
    for(int i=1;i<bits;i+=2)need(!has(result,i),"odd terminal cost");
}
static Word *solve(bool widen){
    if(m<15)return full(false);
    Word *out=alloc((size_t)words(H+1),sizeof(Word));
    middle(out);
    if(widen && width+64<=130*m)width+=64;
    Word *p=alloc((size_t)words(2*width+1),sizeof(Word));
    fringe(p);
    for(int j=0;j<width;j++){
        need(!has(out,L+j)||has(p,2*j),"lost lower witness");
        if(has(p,2*j))mark(out,L+j);
    }
    for(int j=0;j<TOP;j++){
        need(!hole(j)||!has(out,H-j),"upper contradiction");
        if(!hole(j))mark(out,H-j);
    }
    drop(p);
    return out;
}
static int cardinality(const Word *p){
    int count=0;
    for(int i=0;i<words(H+1);i++){
        Word v=p[i];
        if(v)need(i*64+__builtin_ctzll(v)>=L && i*64+63-__builtin_clzll(v)<=H,
                  "support outside extrema");
        count+=__builtin_popcountll(v);
    }
    need(has(p,L)&&has(p,H)&&count<=H-L+1,"support bounds");
    if(m<15)need(count==known[m+1],"published mismatch");
    else need(width>0 && width<=130*m && seeds>=3 && seeds<=512,"receipt invariants");
    return count;
}

/* Canonical, machine-local receipts. FNV-1a-64 checks accidental changes,
 * not authorship. Only a trusted private directory is supported. */
static Word exe;
static Word identity(void){
    int fd=open("/proc/self/exe",O_RDONLY);
    need(fd>=0,"executable");
    Byte buf[8192];
    Word h=OFFSET;
    for(;;){
        ssize_t z=read(fd,buf,sizeof buf);
        if(z<0 && errno==EINTR)continue;
        need(z>=0,"executable read");
        if(!z)break;
        h=digest(h,buf,(size_t)z);
    }
    need(!close(fd),"executable close");
    return h;
}
static size_t receipt(char *buf,const Word *p,int count){
    int n=snprintf(buf,CAP,"A008781 %016"PRIx64" %d %d %d %d %d %d ",
                   exe,m+1,L,H,count,width,seeds);
    need(n>0 && n<CAP-MAXW-32,"header");
    for(int j=0;j<width;j++)buf[n++]=has(p,L+j)?'1':'0';
    Word h=digest(OFFSET,buf,(size_t)n);
    need(snprintf(buf+n,32," %016"PRIx64"\n",h)==18,"checksum");
    return (size_t)n+18;
}
static int number(const char *s,int max){
    need(s && *s && *s!='0',"expected positive decimal");
    int n=0;
    for(;*s;s++){
        need(*s>='0'&&*s<='9',"nondecimal input");
        n=n*10+(*s-'0');
        need(n<=max,"out of range");
    }
    return n;
}
static void filename(char *s,int n){need(snprintf(s,12,"%03d.dat",n)==7,"filename");}
static void sync_fd(int fd,const char *why){
    int r;
    do r=fsync(fd);while(r<0 && errno==EINTR);
    need(r==0,why);
}
static void save(int dir,int n,const char *buf,size_t len){
    char file[12];filename(file,n);
    /* Unlinked inode until the whole receipt is durable. linkat never replaces. */
    int fd=openat(dir,".",O_TMPFILE|O_WRONLY,0600);
    need(fd>=0,"O_TMPFILE unavailable");
    need(fchmod(fd,0600)==0,"receipt permissions");
    while(len){
        ssize_t z=write(fd,buf,len);
        if(z<0 && errno==EINTR)continue;
        need(z>0,"receipt write");
        buf+=z;len-=(size_t)z;
    }
    sync_fd(fd,"receipt sync");
    need(!linkat(fd,"",dir,file,AT_EMPTY_PATH),"receipt commit");
    need(!close(fd),"receipt linked, verify directory after close failure");
    sync_fd(dir,"receipt linked, verify directory after sync failure");
}
static int restore(int dir,int n){
    init(n);
    char file[12],buf[CAP],hdr[160],tail[32];
    filename(file,n);
    int fd=openat(dir,file,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    struct stat st;
    need(fd>=0 && !fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_nlink==1 &&
         st.st_size>18 && st.st_size<CAP,"receipt file");
    size_t len=(size_t)st.st_size;
    for(size_t left=len;left;){
        ssize_t z=read(fd,buf+(len-left),left);
        if(z<0 && errno==EINTR)continue;
        need(z>0,"receipt read");
        if((size_t)z>left){need(false,"receipt length");return 0;}
        left-=(size_t)z;
    }
    need(!close(fd),"receipt read close");
    size_t body=len-18;
    need(snprintf(tail,sizeof tail," %016"PRIx64"\n",digest(OFFSET,buf,body))==18 &&
         !memcmp(buf+body,tail,18),"damaged receipt");
    int b=snprintf(hdr,sizeof hdr,"A008781 %016"PRIx64" %d %d %d ",exe,n,L,H);
    need(b>0 && (size_t)b<sizeof hdr && (size_t)b<body && !memcmp(buf,hdr,(size_t)b),
         "identity or endpoint mismatch");
    char *s=buf+b;
    buf[body]='\0';
    int field[3];
    for(int i=0;i<3;i++){
        char *end=strchr(s,' ');
        need(end!=NULL,"field");
        *end='\0';
        field[i]=strcmp(s,"0")?number(s,H+1):0;
        s=end+1;
    }
    int count=field[0],w=field[1];
    need((size_t)(s-buf)+(size_t)w==body && w<=130*m,"mask width");
    if(n<=15)need(count==known[n] && !w && !field[2],"prefix");
    else{
        need(w && *s=='1' && field[2]>=3 && field[2]<=512 && L+w<=H-TOP,"recipe");
        int v=H-L+1-5-w;
        for(int i=0;i<w;i++){
            need(s[i]=='0'||s[i]=='1',"mask digit");
            v+=s[i]=='1';
        }
        need(v==count,"receipt count");
    }
    return count;
}
static int directory(const char *path,int target){
    int fd=open(path,O_DIRECTORY|O_RDONLY|O_NOFOLLOW);
    need(fd>=0 && !flock(fd,LOCK_EX|LOCK_NB),"directory missing or busy");
    struct stat attr;
    need(!fstat(fd,&attr) && attr.st_uid==geteuid() && (attr.st_mode&0777)==0700,
         "use an owned mode 0700 directory");
    int copy=dup(fd);
    need(copy>=0,"directory descriptor");
    DIR *d=fdopendir(copy);
    if(!d)(void)close(copy);
    need(d!=NULL,"directory stream");
    int last=0;
    for(;;){
        errno=0;
        struct dirent *e=readdir(d);
        if(!e){need(!errno,"directory read");break;}
        const char *s=e->d_name;
        if(!strcmp(s,".")||!strcmp(s,".."))continue;
        need(strlen(s)==7 && !strcmp(s+3,".dat") && strspn(s,"0123456789")==3,
             "unexpected directory entry");
        int n=(s[0]-'0')*100+(s[1]-'0')*10+s[2]-'0';
        need(n>=1&&n<=target,"invalid index or shrinking target");
        if(n>last)last=n;
    }
    need(!closedir(d),"directory close");
    for(int i=1;i<=last;i++){
        int count=restore(fd,i);
        committed=i;
        need(printf("%d %d\n",i,count)>0,"prefix output");
    }
    need(!fflush(stdout),"prefix flush");
    scanning=false;
    return fd;
}
static void report(double t){
    fprintf(stderr,"n=%d L=%d H=%d W=%d seeds=%d peak_keys=%zu attempts=%"PRIu64
            " heap_bytes=%zu rss_KiB=%ld elapsed=%.6f total=%.6f committed=%d\n",
            m+1,L,H,width,seeds,keys,attempts,peak,rss(),now()-t,now()-start,committed);
}
static void check(void){
    Word s[3]={UINT64_MAX,1,1},d[5];
    for(int r=0;r<=128;r++){
        memset(d,0,sizeof d);
        merge(d,5,s,3,r);
        for(int i=0;i<320;i++)need(has(d,i)==(i>=r && i-r<192 && has(s,i-r)),"shift");
    }
    for(int n=1;n<=15;n++){
        init(n);
        Word *p=solve(false);
        int count=cardinality(p);
        printf("%d %d\n",n,count);
        drop(p);
    }
    /* Development regressions from the independent unrestricted DP.
       FNV over one membership byte per U=0..H, independent of host byte order. */
    const Word expected[]={UINT64_C(0xd3501e27b9042617),UINT64_C(0x2d154f6a1a1282cf)};
    for(int n=16;n<=17;n++){
        init(n);
        Word *p=solve(false);
        int v=cardinality(p);
        Word h=OFFSET;
        for(int i=0;i<=H;i++){
            Byte present=(Byte)has(p,i);
            h=digest(h,&present,1);
        }
        need(v==(n==16?9604:12372) && h==expected[n-16],"production support regression");
        int z=words(H+1);
        Word copy[320];
        need(z<=320,"check buffer");
        memcpy(copy,p,(size_t)z*sizeof(Word));drop(p);
        init(n);p=solve(true);
        need(v==cardinality(p) && !memcmp(copy,p,(size_t)z*sizeof(Word)),"wider fringe");
        drop(p);
    }
}
int main(int argc,char **argv){
    start=heartbeat=now();
    bool run=argc==4 && !strcmp(argv[1],"run");
    bool probe=argc==3 && !strcmp(argv[1],"probe");
    bool test=argc==2 && !strcmp(argv[1],"check");
    need(run||probe||test,"usage: a008781 check | probe N | run MAX EXISTING_PRIVATE_DIR");
    int target=test?17:number(argv[2],MAXN);
    need(signal(SIGINT,interrupt)!=SIG_ERR && signal(SIGTERM,interrupt)!=SIG_ERR,"signals");
    scanning=run;
    exe=identity();
    certificates();
    if(test){check();need(!live && !fflush(stdout),"test closure");return 0;}
    int dir=run?directory(argv[3],target):-1;
    for(int n=run?committed+1:target;n<=target;n++){
        init(n);
        double t=now();
        if(t-start>=3000 || stopped){
            fprintf(stderr,"PARTIAL committed=%d next=%d\n",committed,n);return 2;
        }
        Word *p=solve(false);
        int count=cardinality(p);
        char buf[CAP];
        size_t len=receipt(buf,p,count);
        drop(p);
        need(!live,"leaked state");
        tick("commit",n);
        if(run){
            save(dir,n,buf,len);
            committed=n;
            need(printf("%d %d\n",n,count)>0,"output");
        }else need(fputs("PROBE ",stdout)>=0 && fwrite(buf,1,len,stdout)==len,"probe output");
        need(!fflush(stdout),"output flush");
        report(t);
    }
    if(run){sync_fd(dir,"directory sync");need(!close(dir),"directory close");}
    fprintf(stderr,"%s target=%d committed=%d elapsed=%.6f\n",run?"COMPLETE":"PROBE",target,committed,now()-start);
    return 0;
}
