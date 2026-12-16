// Is defending worth it? The same brain, with and without players getting back.
#include <cstdio>
#include "brains/c3.h"
#include "brains/c6.h"
using namespace cf;
static void run(const char*nm,Brain a,Brain b){int n=400,w=0,l=0;double g[2]={},sh[2]={};for(int i=0;i<n;i++){int S=i&1;Match m;startMatch(m,500+i/2);TeamAction x[2]={},y[2]={};Events ev;while(!finished(m)){if(m.tick%2==0)for(int t=0;t<2;t++){x[t]=y[t];y[t]=think(lookFrom(m,t),t==S?a:b);}step(m,x[0],x[1],ev);for(int k=0;k<ev.n;k++)if(ev.e[k].type==EV_SHOT)sh[teamOf(ev.e[k].player)!=S]++;}
 g[0]+=m.score[S];g[1]+=m.score[1-S];w+=m.score[S]>m.score[1-S];l+=m.score[S]<m.score[1-S];}
 printf("  %-22s wins %3d, loses %3d; goals %.1f-%.1f, shots %.0f-%.0f\n",nm,w,l,g[0]/n,g[1]/n,sh[0]/n,sh[1]/n);}
int main(){for(int t=0;t<2;t++){Brain z=t?BRAIN_C6:BRAIN_C3,o=t?BRAIN_C3:BRAIN_C6;printf("%s trained with %d back, against its rival:\n",t?"C6":"C3",z.back);for(int k=0;k<=3;k++){Brain a=z;a.back=k;char s[40];sprintf(s,"  %d back",k);run(s,a,o);}}}
