#include "../src/engine/ikarem.h"
#include <stdio.h>
#include <time.h>
int main(void){ for(int c=0;c<3;c++){ ikarem_t*e=ik_create(44100); ik_set(e,IK_TIME,c==0?1200:c==1?400:160); ik_set(e,IK_DIV_L,c==2?2:0); ik_set(e,IK_DIV_R,c==2?2:0); ik_set(e,IK_FB_L,1); ik_set(e,IK_FB_R,1); float l[128],r[128]; unsigned s=1; struct timespec a,b; clock_gettime(CLOCK_MONOTONIC,&a); int N=5000; for(int i=0;i<N;i++){ for(int k=0;k<128;k++){ s=s*1664525+1013904223; l[k]=r[k]=(int)s*1e-10f; } ik_render(e,l,r,l,r,128);} clock_gettime(CLOCK_MONOTONIC,&b); double us=((b.tv_sec-a.tv_sec)*1e9+(b.tv_nsec-a.tv_nsec))/1e3/N; printf("clock %.0f Hz: %.1f us per 128-frame block, %.2f %% of real time\n",ik_clock_hz(e,0),us,us/29.02); ik_destroy(e);} }
