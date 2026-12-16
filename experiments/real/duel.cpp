// Is passing worth it? The same coach, with and without passing.
#include <cstdio>
#include <initializer_list>
#include "core/brain.h"
using namespace cf;
static void run(const char*nm,Style p,Style s){int w=0,l=0,n=400;double g[2]={},sh=0,pa=0,ok=0;for(int i=0;i<n;i++){int S=i&1;Match m;startMatch(m,500+i/2);TeamAction a[2]={},b[2]={};Events ev;bool ps=false;while(!finished(m)){if(m.tick%2==0)for(int t=0;t<2;t++){a[t]=b[t];b[t]=think(lookFrom(m,t),t==S?p:s);}step(m,a[0],a[1],ev);for(int k=0;k<ev.n;k++){auto&e=ev.e[k];bool us=teamOf(e.player)==S;if(e.type==EV_SHOT)sh++,ps=false;if(e.type==EV_PASS){ps=us;pa+=us;}if(e.type==EV_CONTROL){ok+=ps&&us&&e.player!=e.other;ps=false;}if(e.type>=EV_TACKLE)ps=false;}}
 g[0]+=m.score[S];g[1]+=m.score[1-S];w+=m.score[S]>m.score[1-S];l+=m.score[S]<m.score[1-S];}
 printf("  %-24s passer wins %3d, loses %3d; goals %.1f-%.1f, shots %.0f, passes %.0f (%.0f%% ok)\n",nm,w,l,g[0]/n,g[1]/n,sh/n,pa/n,100*ok/pa);}
int main(){printf("tackle %d carry %d cut %d\n",TACKLE_FRONT,CARRY_SPEED,CUT_PASS);
 for(int pressure:{2600,4500}){Style a={2,13000,pressure,50,2500},b=a;b.pressure=0;run(pressure==2600?"passes late":"passes early",a,b);}
 Style a={1,13000,4500,50,2500},b={2,13000,2600,50,2500};run("early, 1 presser v late",a,b);}
