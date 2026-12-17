// Compares exam settings over simulated nights of on-chip learning.
#include <atomic>
#include <cstdio>
#include <cmath>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include "brains/c3.h"
#include "brains/c6.h"
#include "core/learner.h"
using namespace cf;
struct M{double diff,pts;};
static M measure(const Brain&x,int team){const Brain&r=team?BRAIN_C3:BRAIN_C6;double d=0,p=0;const int n=2000;for(int i=0;i<n;i++){Match m;startMatch(m,700000000u+i);Events ev;TeamAction a[2]={},b[2]={};while(!finished(m)){if(m.tick%2==0)for(int t=0;t<2;t++){a[t]=b[t];b[t]=think(lookFrom(m,t),t==team?x:r);}step(m,a[0],a[1],ev);}int g=m.score[team]-m.score[1-team];d+=g;p+=g>0?1:g?0:.5;}return{d/n,100*p/n};}
struct O{const char*nm;int pairs,stride,updates,exam,mark,confirm;};
int main(){const O o[]={{"as now          ",24,6,8,100,10,0},{"second exam     ",24,6,8,100,10,400},{"big batch+second",96,12,4,100,10,400}};const int N=4;
 M b[2]={measure(BRAIN_C3,0),measure(BRAIN_C6,1)};printf("before C3 %+.3f %.1f%%  C6 %+.3f %.1f%%\n",b[0].diff,b[0].pts,b[1].diff,b[1].pts);fflush(stdout);
 std::atomic<int> nx{0};std::mutex mu;double sum[3][2]={},sq[3][2]={};int ex[3][2]={},pr[3][2]={};
 auto w=[&]{for(int j;(j=nx++)<3*2*N;){int oi=j/2%3,t=j%2,n=j/6;const O&q=o[oi];LearnerSettings s;s.pairs=q.pairs;s.stride=q.stride;s.updates=q.updates;s.examMatches=q.exam;s.passMark=q.mark;s.confirm=q.confirm;s.attack=t?80:160;s.defence=t?130:60;
  auto l=std::make_unique<Learner>();l->begin(t?BRAIN_C6:BRAIN_C3,t?BRAIN_C3:BRAIN_C6,s,5000+n*7919+t);while(l->matches<40000)l->update();M m=measure(l->champion,t);double g=m.diff-b[t].diff;
  std::lock_guard<std::mutex> k(mu);sum[oi][t]+=g;sq[oi][t]+=g*g;ex[oi][t]+=l->exams;pr[oi][t]+=l->promotions;printf("%s %s night %d: change %+.3f goals, %+.1f points, passed %d of %d\n",q.nm,t?"C6":"C3",n,g,m.pts-b[t].pts,(int)l->promotions,(int)l->exams);fflush(stdout);}};
 std::vector<std::thread> p;for(unsigned i=0;i<std::thread::hardware_concurrency();i++)p.emplace_back(w);for(auto&x:p)x.join();
 for(int i=0;i<3;i++)for(int t=0;t<2;t++)printf("TOTAL %s %s: %+.3f goals, passed %d of %d\n",o[i].nm,t?"C6":"C3",sum[i][t]/N,pr[i][t],ex[i][t]);}
