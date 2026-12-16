// Tiny RV32IM machine: runs a flat program, estimates cycles per function.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <map>
#include <string>
#include <algorithm>
static uint8_t M[8<<20];static uint32_t x[32];
static uint32_t R_(int f7,int r2,int r1,int f3,int rd){return f7<<25|r2<<20|r1<<15|f3<<12|rd<<7|0x33;}
static uint32_t I_(int im,int r1,int f3,int rd,int op){return (uint32_t)(im&4095)<<20|r1<<15|f3<<12|rd<<7|op;}
static uint32_t S_(int im,int r2,int r1){return (uint32_t)(im>>5&127)<<25|r2<<20|r1<<15|2<<12|(im&31)<<7|0x23;}
static uint32_t J_(int o,int rd){return (uint32_t)(o>>20&1)<<31|(o>>1&1023)<<21|(o>>11&1)<<20|(o>>12&255)<<12|rd<<7|0x6f;}
static uint32_t B_(int o,int r1,int f3){return (uint32_t)(o>>12&1)<<31|(o>>5&63)<<25|r1<<15|f3<<12|(o>>1&15)<<8|(o>>11&1)<<7|0x63;}
static uint32_t wide(uint32_t h){int q=h&3,f=h>>13&7,rd=h>>7&31,r2=h>>2&31,a=(h>>7&7)+8,b=(h>>2&7)+8;int i6=(int)((h>>12&1)<<5|(h>>2&31));if(i6&32)i6-=64;
 int lw=(h>>10&7)<<3|(h>>6&1)<<2|(h>>5&1)<<6;int j=(h>>12&1)<<11|(h>>11&1)<<4|(h>>9&3)<<8|(h>>8&1)<<10|(h>>7&1)<<6|(h>>6&1)<<7|(h>>3&7)<<1|(h>>2&1)<<5;if(j&2048)j-=4096;
 int br=(h>>12&1)<<8|(h>>10&3)<<3|(h>>5&3)<<6|(h>>3&3)<<1|(h>>2&1)<<5;if(br&256)br-=512;
 if(q==0){if(f==0)return I_((h>>11&3)<<4|(h>>7&15)<<6|(h>>6&1)<<2|(h>>5&1)<<3,2,0,b,0x13);if(f==2)return I_(lw,a,2,b,3);if(f==6)return S_(lw,b,a);}
 if(q==1){if(f==0)return I_(i6,rd,0,rd,0x13);if(f==1)return J_(j,1);if(f==2)return I_(i6,0,0,rd,0x13);if(f==3){if(rd==2){int n=(h>>12&1)<<9|(h>>6&1)<<4|(h>>5&1)<<6|(h>>3&3)<<7|(h>>2&1)<<5;if(n&512)n-=1024;return I_(n,2,0,2,0x13);}return (uint32_t)i6<<12|rd<<7|0x37;}
  if(f==4){int k=h>>10&3;if(k==0)return I_(i6&31,a,5,a,0x13);if(k==1)return I_((i6&31)|1024,a,5,a,0x13);if(k==2)return I_(i6,a,7,a,0x13);int z=h>>5&3;return z==0?R_(32,b,a,0,a):R_(0,b,a,z==1?4:z==2?6:7,a);}
  if(f==5)return J_(j,0);return B_(br,a,f==6?0:1);}
 if(q==2){if(f==0)return I_(i6&31,rd,1,rd,0x13);if(f==2)return I_((h>>12&1)<<5|(h>>4&7)<<2|(h>>2&3)<<6,2,2,rd,3);if(f==4){if(!(h>>12&1))return r2?R_(0,r2,0,0,rd):I_(0,rd,0,0,0x67);return r2?R_(0,r2,rd,0,rd):(rd?I_(0,rd,0,1,0x67):0x100073);}if(f==6)return S_((h>>9&15)<<2|(h>>7&3)<<6,r2,2);}
 return 0;}
int main(int c,char**v){FILE*f=fopen(v[1],"rb");fread(M,1,sizeof M,f);fclose(f);std::vector<std::pair<uint32_t,std::string>> sy;if(c>2){f=fopen(v[2],"r");char a[32],t[8],n[512];while(fscanf(f,"%31s %7s %511[^\n]",a,t,n)==3)if(*t=='t'||*t=='T'||*t=='W'||*t=='w')sy.push_back({(uint32_t)strtoul(a,0,16),n});fclose(f);}
 std::vector<uint32_t> hit(1<<20);uint32_t pc=0;uint64_t cy=0,in=0;x[2]=sizeof M-16;auto r32=[&](uint32_t a){uint32_t w;if(a>sizeof M-4){printf("bad %x pc %x\n",a,pc);exit(1);}memcpy(&w,M+a,4);return w;};
 for(;;){uint32_t i=r32(pc);int L=4;if((i&3)!=3)L=2,i=wide(i&0xffff);uint32_t op=i&127,rd=i>>7&31,f3=i>>12&7,a=x[i>>15&31],b=x[i>>20&31],nx=pc+L,o=0;int32_t im=(int32_t)i>>20;int k=1;bool w=true;in++;
  switch(op){case 0x37:o=i&~4095u;break;case 0x17:o=pc+(i&~4095u);break;
  case 0x6f:{int32_t j=((int32_t)i>>31<<20)|(i&0xff000)|(i>>9&0x800)|(i>>20&0x7fe);o=nx;nx=pc+j;k=2;break;}
  case 0x67:o=nx;nx=(a+im)&~1u;k=3;break;
  case 0x63:{int32_t j=((int32_t)i>>31<<12)|(i<<4&0x800)|(i>>20&0x7e0)|(i>>7&0x1e);bool t=f3==0?a==b:f3==1?a!=b:f3==4?(int32_t)a<(int32_t)b:f3==5?(int32_t)a>=(int32_t)b:f3==6?a<b:a>=b;w=false;if(t)nx=pc+j,k=3;break;}
  case 0x03:{uint32_t q=a+im;if(q>=sizeof M-4){printf("bad load %x pc %x\n",q,pc);exit(1);}k=2;uint32_t z=0;if(f3==0)o=(int8_t)M[q];else if(f3==4)o=M[q];else if(f3==1||f3==5){memcpy(&z,M+q,2);o=f3==1?(int16_t)z:z;}else o=r32(q);break;}
  case 0x23:{uint32_t q=a+(((int32_t)i>>25<<5)|rd);w=false;if(q>=sizeof M-4){printf("bad store %x pc %x\n",q,pc);exit(1);}memcpy(M+q,&b,1<<f3);break;}
  case 0x13:{uint32_t s=i>>20&31;o=f3==0?a+im:f3==1?a<<s:f3==2?(int32_t)a<im:f3==3?a<(uint32_t)im:f3==4?a^im:f3==5?(i>>30&1?(uint32_t)((int32_t)a>>s):a>>s):f3==6?a|im:a&im;break;}
  case 0x33:if(i>>25==1){int64_t A=(int32_t)a,B=(int32_t)b;if(f3==0)o=a*b;else if(f3==1)o=(A*B)>>32,k=2;else if(f3==2)o=(A*(int64_t)(uint64_t)b)>>32,k=2;else if(f3==3)o=((uint64_t)a*b)>>32,k=2;else{k=18;bool ov=a==0x80000000u&&b==~0u;o=f3==4?(b?(ov?a:(uint32_t)((int32_t)a/(int32_t)b)):~0u):f3==5?(b?a/b:~0u):f3==6?(b?(ov?0:(uint32_t)((int32_t)a%(int32_t)b)):a):(b?a%b:a);}}
   else{uint32_t s=b&31;o=f3==0?(i>>30&1?a-b:a+b):f3==1?a<<s:f3==2?(int32_t)a<(int32_t)b:f3==3?a<b:f3==4?a^b:f3==5?(i>>30&1?(uint32_t)((int32_t)a>>s):a>>s):f3==6?a|b:a&b;}break;
  case 0x73:{printf("result %08x, %.1f M instructions, %.1f M cycles\n",x[10],in/1e6,cy/1e6);std::sort(sy.begin(),sy.end());std::map<std::string,uint64_t> t;size_t s=0;for(uint32_t p=0;p<hit.size();p++)if(hit[p]){while(s+1<sy.size()&&sy[s+1].first<=p*2)s++;t[sy.empty()?"?":sy[s].second]+=hit[p];}std::vector<std::pair<uint64_t,std::string>> q;for(auto&z:t)q.push_back({z.second,z.first});std::sort(q.rbegin(),q.rend());for(size_t z=0;z<q.size()&&z<9&&c>3;z++)printf("   %4.1f%%  %.90s\n",100.*q[z].first/cy,q[z].second.c_str());return 0;}
  default:printf("bad op %x pc %x\n",op,pc);return 1;}
  if(w&&rd)x[rd]=o;hit[pc>>1]+=k;cy+=k;pc=nx;}}
