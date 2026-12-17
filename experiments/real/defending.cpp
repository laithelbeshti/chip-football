// Do they defend? Counts the players between the ball and their goal.
#include <cstdio>
#include BC3
#include BC6
using namespace cf;
int main(){long n[2]={},behind[2]={},hist[2][5]={},near5[2]={},mark[2]={},opp[2]={},role[2][5]={};
for(int s=1;s<=300;s++){Match m;startMatch(m,s);TeamAction now[2]={},nx[2]={};Events ev;int had=-1,got=0;
 while(m.tick<MATCH_TICKS-1){if(m.tick%TICKS_PER_DECISION==0){now[0]=nx[0];now[1]=nx[1];nx[0]=think(lookFrom(m,0),BRAIN_C3);nx[1]=think(lookFrom(m,1),BRAIN_C6);}step(m,now[0],now[1],ev);
 if(m.owner>=0&&teamOf(m.owner)!=had){had=teamOf(m.owner);got=m.tick;}if(m.pause||m.owner<0||isKeeper(m.owner))continue;if(m.tick-got<40)continue;int d=1-teamOf(m.owner);View v=lookFrom(m,d);if(v.ball.x>15000||v.ball.x<5000)continue;
 n[d]++;int b=0;for(int i=1;i<TEAM;i++){if(dist(v.me[i],GOAL_MINE)<dist(v.ball,GOAL_MINE)){b++;role[d][i]++;}if(dist(v.me[i],v.ball)<5000)near5[d]++;}
 behind[d]+=b;hist[d][b]++;
 for(int o=1;o<TEAM;o++){if(v.owner==TEAM+o||v.opp[o].x>18000)continue;opp[d]++;for(int i=1;i<TEAM;i++)if(dist(v.me[i],v.opp[o])<3000){mark[d]++;break;}}}}
for(int d=0;d<2;d++){printf("%s defending, rival had it 2+ s, ball 5-15 m from goal: %.1f outfielders goal-side (0:%ld%% 1:%ld%% 2:%ld%% 3:%ld%% 4:%ld%%), %.1f within 5 m of it, free attackers marked %ld%%\n   behind ball: defender %ld%% left %ld%% right %ld%% striker %ld%%\n",d?"C6":"C3",behind[d]/(double)n[d],100*hist[d][0]/n[d],100*hist[d][1]/n[d],100*hist[d][2]/n[d],100*hist[d][3]/n[d],100*hist[d][4]/n[d],near5[d]/(double)n[d],100*mark[d]/(opp[d]?opp[d]:1),100*role[d][1]/n[d],100*role[d][2]/n[d],100*role[d][3]/n[d],100*role[d][4]/n[d]);}}
