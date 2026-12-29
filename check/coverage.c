/* Development fixture only. No terminal frontier, no term enumeration. */
#define main production_main
#include "../src/a008781.c"
#undef main
int main(void){
    start=heartbeat=now();
    for(int n=16;n<=128;n++){
        init(n);
        double t=now();
        Word *p=alloc((size_t)words(H+1),sizeof(Word));
        middle(p);
        need(width==needed(p) && width>0 && width<=130*m,"coverage");
        drop(p);
        report(t);
    }
    return 0;
}
