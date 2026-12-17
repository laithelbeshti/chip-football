// Counts every kind of event per match, and how long the ball is dead or in the air.
#include <cstdio>
#include "brains/c3.h"
#include "brains/c6.h"
using namespace cf;
int main(int argc,char**){const char*K[]={"pass","shot","control","tackle","save","goal","clearance","kickin","corner","foul","freekick","indirect","tenmetres","penalty","header","volley"};
 double c[16]={};int n=400;double maxdead=0,deadT=0,air=0,run=0;int lobs=0;
 for(int i=0;i<n;i++){Match m;startMatch(m,900+i);TeamAction a[2]={},b[2]={};Events ev;int dl=0;
 while(!finished(m)){if(m.tick%2==0)for(int t=0;t<2;t++){a[t]=b[t];b[t]=(argc>1?think(lookFrom(m,t),t?BRAIN_C6:BRAIN_C3):think(lookFrom(m,t),(t^(i&1))?PATIENT:ATTACKING));}
  step(m,a[0],a[1],ev);if(m.dead){dl++;deadT++;if(dl>maxdead)maxdead=dl;}else dl=0;if(m.z>0)air++;run++;
  for(int k=0;k<ev.n;k++){c[ev.e[k].type]++;if(ev.e[k].type==EV_PASS&&m.vz>200)lobs++;}}}
 for(int k=0;k<16;k++)printf("%s %.2f  ",K[k],c[k]/n);printf("\nlobs %.1f, dead %.1f%% of time, longest %.1fs, airborne %.1f%%\n",lobs/(double)n,100*deadT/run,maxdead/20,100*air/run);}
