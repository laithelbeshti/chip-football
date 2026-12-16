// Both teams learn together for a night, as on the chips. Writes their brains.
#include <cstdio>
#include <string>
#include <thread>
#include <vector>
#include "brains/c3.h"
#include "brains/c6.h"
#include "core/learner.h"
using namespace cf;
int main(){const int N=4;std::vector<std::thread> t;for(int n=0;n<N;n++)t.emplace_back([n]{auto*L=new Learner[2];LearnerSettings s;L[0].begin(BRAIN_C3,BRAIN_C6,s,11+n*7);L[1].begin(BRAIN_C6,BRAIN_C3,s,12+n*7);
 for(int u=0;u<8*12;u++)for(int k=0;k<2;k++)if(L[k].update())L[1-k].rival=L[k].champion;
 for(int k=0;k<2;k++){std::string p="build/night"+std::to_string(n)+(k?"-c6.h":"-c3.h");FILE*f=fopen(p.c_str(),"w");fprintf(f,"#pragma once\n#include \"../core/brain.h\"\nstatic const cf::Brain %s = {{",k?"BRAIN_C6":"BRAIN_C3");for(int w:L[k].champion.w)fprintf(f,"%d,",w);fprintf(f,"},%d};\n",L[k].champion.back);fclose(f);}
 printf("night %d: exams passed C3 %d, C6 %d of 12\n",n,(int)L[0].promotions,(int)L[1].promotions);});for(auto&x:t)x.join();}
