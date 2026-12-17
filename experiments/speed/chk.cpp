// Checks that the fast maths gives exactly the same answers as the simple maths.
#include <cstdio>
#include "core/brain.h"
using namespace cf;
int main(){uint32_t r=1;long bad=0;for(long i=0;i<300000000;i++){uint32_t n=nextRandom(r);if(i%3==0)n>>=n&31;if(isqrtChip(n)!=isqrt(n))bad++;}
for(uint32_t k=1;k<65536;k++)for(int d=-1;d<2;d++){uint32_t n=k*k+d;if(isqrtChip(n)!=isqrt(n))bad++;}if(isqrtChip(4294967295u)!=65535)bad++;printf("roots wrong: %ld\n",bad);bad=0;
for(long i=0;i<50000000;i++){int64_t b=1+nextRandom(r)%2400000000u,a=nextRandom(r)%b;if(share1024(a,b)!=a*1024/b)bad++;}printf("shares wrong: %ld\n",bad);bad=0;
for(int i=0;i<3000000;i++){int16_t w[netSize(18)];int32_t in[18];for(auto&x:w)x=(int16_t)(nextRandom(r)%30721-15360)/(1+i%9);for(auto&x:in)x=nextRandom(r)%3?(int32_t)(nextRandom(r)%2049)-1024:0;uint32_t sh=nextRandom(r)&0x3ffff;if(Scorer<18>(w,in,sh)(in)!=score(w,in,18))bad++;}printf("scores wrong: %ld\n",bad);}
