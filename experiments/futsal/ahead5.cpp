// A player with the ball tries every option in simulated futures, then picks.
// Same brains otherwise. Shows how much better the choices could be.
#include <algorithm>
#include <initializer_list>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <vector>
#include "brains/c3.h"
#include "brains/c6.h"
using namespace cf;
enum{STOP,RUNS,SHOTS,PASSES,THROUGH,KINDS};
struct Cand{PlayerAction a;int kind;};
static int H=40,K=8;
static double worth(const Match&m,int t,const Match&b){double g=1000.*((m.score[t]-b.score[t])-(m.score[1-t]-b.score[1-t]));View v=lookFrom(m,t);if(m.pause)return g;int who=v.owner>=0?(v.owner<5?1:-1):(v.theirs?-1:1);return g+60*who+ (v.ball.x-20000)/200.;}
static void options(const View&v,int me,int set,std::vector<Cand>&c){
 for(Vec d:COMPASS){Cand x{};Vec t=insideZone(insidePitch({v.me[me].x+d.x*3,v.me[me].y+d.y*3}),me);runTo(x.a,v.me[me],t);x.kind=RUNS;c.push_back(x);}
 if(dist(v.ball,GOAL_THEIRS)<SHOT_RANGE)for(int s=-1;s<=1;s+=2){Cand x{};kickTo(x.a,v.ball,{PITCH_L,PITCH_W/2+s*(GOAL_HALF-400)},255);x.kind=SHOTS;c.push_back(x);}
 for(int i=1;i<TEAM;i++)if(i!=me){Vec p=v.me[i],w=v.meVel[i];Vec t=insidePitch({p.x+w.x*8,p.y+w.y*8});Cand x{};kickTo(x.a,v.ball,t,clampi((dist(v.ball,t)/32+260)*255/KICK_SPEED,1,250));x.kind=PASSES;c.push_back(x);
  if(set>0)for(Vec q:{Vec{4000,0},Vec{3000,3000},Vec{3000,-3000}}){Vec t2=insidePitch({p.x+q.x,p.y+q.y});Cand y{};kickTo(y.a,v.ball,t2,clampi((dist(v.ball,t2)/32+220)*255/KICK_SPEED,1,250));y.kind=THROUGH;c.push_back(y);}}}
struct R{double f=0,a=0;long n=0,changed=0,from[KINDS]={},to[KINDS]={},pas=0;};
static R play(int S,const Brain&A,const Brain&B,uint32_t seed,int set){R r;Match m;startMatch(m,seed);TeamAction now[2]={},nx[2]={};Events ev;const Brain*br[2];br[S]=&A;br[1-S]=&B;uint32_t dice=seed*77+5;
 while(!finished(m)){if(m.tick%2==0){for(int t=0;t<2;t++){now[t]=nx[t];nx[t]=think(lookFrom(m,t),*br[t]);}
   View v=lookFrom(m,S);int me=v.owner;
   if(set>=0&&me>0&&me<5&&!m.pause&&!m.dead&&v.held>=CONTROL_TICKS-2){
     std::vector<Cand> c;Cand own{};own.a=nx[S].p[me];own.kind=own.a.power==0?RUNS:own.a.power==255?SHOTS:PASSES;c.push_back(own);options(v,me,set,c);
     std::vector<double> val(c.size());double bv=-1e18;int bi=0;
     for(size_t i=0;i<c.size();i++){for(int k=0;k<K;k++){Match q=m;q.rng=dice+k*7919+1;Events e2;TeamAction n2[2]={now[0],now[1]},x2[2]={nx[0],nx[1]};x2[S].p[me]=c[i].a;
        for(int h=0;h<H&&!finished(q);h++){if(h%2==0&&h){for(int t=0;t<2;t++){n2[t]=x2[t];x2[t]=think(lookFrom(q,t),*br[t]);}}step(q,n2[0],n2[1],e2);}
        val[i]+=worth(q,S,m)/K;}
       double x=val[i]+(i==0?25:0);if(x>bv)bv=x,bi=i;}
     dice=dice*1664525+1013904223;r.n++;if(bi){r.changed++;r.from[c[0].kind]++;r.to[c[bi].kind]++;}nx[S].p[me]=c[bi].a;}}
  step(m,now[0],now[1],ev);for(int k=0;k<ev.n;k++)r.pas+=ev.e[k].type==EV_PASS&&teamOf(ev.e[k].player)==S;}
 r.f=m.score[S];r.a=m.score[1-S];return r;}
int main(int c,char**v){int n=atoi(v[1]);H=atoi(v[2]);K=atoi(v[3]);for(int T=0;T<2;T++)for(int set=-1;set<1;set++){const Brain&A=T?BRAIN_C6:BRAIN_C3,&B=T?BRAIN_C3:BRAIN_C6;std::vector<R> r(n);std::atomic<int> nx{0};std::vector<std::thread> th;for(int t=0;t<8;t++)th.emplace_back([&]{for(int i;(i=nx++)<n;)r[i]=play(i&1,A,B,5000+i/2,set);});for(auto&t:th)t.join();
 R s;int w=0,l=0;for(auto&x:r){s.f+=x.f;s.a+=x.a;s.n+=x.n;s.changed+=x.changed;s.pas+=x.pas;w+=x.f>x.a;l+=x.f<x.a;for(int k=0;k<KINDS;k++)s.from[k]+=x.from[k],s.to[k]+=x.to[k];}
 printf("%s %-24s won %3d%% lost %3d%%, goals %.1f-%.1f, passes %.0f",T?"C6":"C3",set<0?"as it is":set?"ahead + through balls":"looking ahead",100*w/n,100*l/n,s.f/n,s.a/n,(double)s.pas/n);
 if(set>=0)printf(" | changed %ld%%: from run/shot/pass %ld/%ld/%ld to run/shot/pass/through %ld/%ld/%ld/%ld",100*s.changed/s.n,100*s.from[1]/s.changed,100*s.from[2]/s.changed,100*s.from[3]/s.changed,100*s.to[1]/s.changed,100*s.to[2]/s.changed,100*s.to[3]/s.changed,100*s.to[4]/s.changed);puts("");fflush(stdout);}}
