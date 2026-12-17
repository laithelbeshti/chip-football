// Half a minute of a match as a bare RISC-V program, for emu.cpp to time.
#include <stddef.h>
#include <stdint.h>
#include "brains/c3.h"
#include "brains/c6.h"
using namespace cf;
extern "C" uint32_t go(){static Match m;startMatch(m,42);static TeamAction now[2],nx[2];Events ev;uint32_t h=1;
 while(m.tick<600){if(m.tick%2==0)for(int t=0;t<2;t++){now[t]=nx[t];nx[t]=think(lookFrom(m,t),t?BRAIN_C6:BRAIN_C3);}step(m,now[0],now[1],ev);for(auto&p:m.pl)h=(h^p.pos.x)*16777619u,h=(h^p.pos.y)*16777619u;}return h;}
extern "C" __attribute__((naked,section(".start"))) void _start(){asm("call go\necall");}
#if 1
extern "C" void*memset(void*d,int c,size_t n){char*p=(char*)d;while(n--)asm volatile("sb %0,0(%1)"::"r"(c),"r"(p++):"memory");return d;}
extern "C" void*memcpy(void*d,const void*s,size_t n){uint32_t*a=(uint32_t*)d;const uint32_t*b=(const uint32_t*)s;if(!(((uintptr_t)d|(uintptr_t)s)&3))while(n>=4){uint32_t t=*b++;asm volatile("sw %0,0(%1)"::"r"(t),"r"(a++):"memory");n-=4;}char*p=(char*)a;const char*q=(const char*)b;while(n--){char t=*q++;asm volatile("sb %0,0(%1)"::"r"(t),"r"(p++):"memory");}return d;}
#endif
