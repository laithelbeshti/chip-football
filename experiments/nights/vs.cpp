// Plays brains saved from the boards (hex files) against the installed ones.
#include <cstdio>
#include <cstring>
#include <cmath>
#include <thread>
#include <vector>
#include "brains/c3.h"
#include "brains/c6.h"
#include "core/brain.h"
using namespace cf;
static Brain rd(const char*f){Brain b;FILE*p=fopen(f,"r");for(size_t i=0;i<sizeof b;i++){unsigned v;if(fscanf(p,"%2x",&v)!=1)throw 1;((uint8_t*)&b)[i]=v;}fclose(p);return b;}
struct R{int w=0,d=0,l=0;double g[2]={},sq=0;};
static R play(const Brain&a,const Brain&b,int n,uint32_t s0){const int T=std::thread::hardware_concurrency();std::vector<R> r(T);std::vector<std::thread> t;
 for(int k=0;k<T;k++)t.emplace_back([&,k]{for(int i=k;i<n;i+=T){Match m;startMatch(m,s0+i);TeamAction x[2]={},y[2]={};Events ev;while(!finished(m)){if(m.tick%2==0)for(int q=0;q<2;q++){x[q]=y[q];y[q]=think(lookFrom(m,q),q?b:a);}step(m,x[0],x[1],ev);}
  int D=m.score[0]-m.score[1];r[k].w+=D>0;r[k].d+=!D;r[k].l+=D<0;r[k].g[0]+=m.score[0];r[k].g[1]+=m.score[1];r[k].sq+=D*D;}});
 for(auto&x:t)x.join();R o;for(auto&x:r){o.w+=x.w;o.d+=x.d;o.l+=x.l;o.g[0]+=x.g[0];o.g[1]+=x.g[1];o.sq+=x.sq;}return o;}
int main(int c,char**v){Brain n3=rd(v[1]),n6=rd(v[2]);int n=atoi(v[3]);int df=0;for(int i=0;i<BRAIN_SIZE;i++)df+=n3.w[i]!=BRAIN_C3.w[i];printf("back %d %d, C3 weights changed %d/%d\n",n3.back,n6.back,df,BRAIN_SIZE);
 struct{const char*nm;const Brain&a,&b;}p[]={{"old C3 v old C6",BRAIN_C3,BRAIN_C6},{"NEW C3 v old C6",n3,BRAIN_C6},{"old C3 v NEW C6",BRAIN_C3,n6},{"NEW C3 v NEW C6",n3,n6},{"NEW C3 v old C3",n3,BRAIN_C3},{"NEW C6 v old C6",n6,BRAIN_C6}};
 for(auto&q:p){R r=play(q.a,q.b,n,77000000);double gd=(r.g[0]-r.g[1])/n,se=sqrt((r.sq/n-gd*gd)/n);printf("%s: left wins %.1f%% draws %.1f%% right %.1f%% goals %.2f-%.2f diff %+.3f +-%.3f\n",q.nm,100.*r.w/n,100.*r.d/n,100.*r.l/n,r.g[0]/n,r.g[1]/n,gd,se);fflush(stdout);}}
