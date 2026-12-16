"""Makes a graphics card copy of the game's code. The rules themselves are not touched."""
import os,re,shutil
shutil.copytree("src","gpu",dirs_exist_ok=True)
for f in ("core/match.h","core/bot.h","core/brain.h"):
    s=open("src/"+f).read()
    s=s.replace("#define CF_HOT inline\n","#define CF_HOT __device__ inline\n")
    s=s.replace("__builtin_clzll","__clzll").replace("__builtin_clz(","__clz(")
    s=s.replace("(uint64_t)__builtin_sqrt((double)n)","(uint64_t)sqrtf((float)n)").replace("#if defined(__x86_64__)","#if 1")
    s=re.sub(r"^constexpr (Style|Vec|Zone|RootTable) ",r"__device__ constexpr \1 ",s,flags=re.M)
    s=s.replace("  void add(EventType","  __device__ void add(EventType").replace("  Scorer(const","  __device__ Scorer(const").replace("  int32_t operator()(","  __device__ int32_t operator()(")
    s=re.sub(r"auto (\w+) = \[(.*?)\]\(",r"auto \1 = [\2] __device__ (",s)
    s=s.replace("constexpr int HIDDEN = 12;","constexpr int HIDDEN = NEURONS;")
    open("gpu/"+f,"w").write(s)
for t in "":
    s=open(f"src/brains/c{t}.h").read(); i=s.index("static const cf::Brain"); j=s.index("=",i); k=s.index(";",j)
    s=s[:i]+f"#define BRAIN_C{t}_INIT "+" ".join(s[j+1:k].split())+"\n"
    open(f"gpu/brains/c{t}.h","w").write(s)
shutil.copy("league.cu","gpu/league.cu")
