"""Packs the trainer and the brains, and starts it on Kaggle as a private notebook.
   push.py <name> <hours> <neurons> <pairs> [weights folder]
Sends only the game's code and brains: nothing from backup/ or firmware/."""
import base64,io,json,os,shutil,subprocess,sys,tarfile
os.chdir(os.path.dirname(os.path.abspath(__file__)))
name,hours,neurons,pairs=sys.argv[1:5]; weights=sys.argv[5] if len(sys.argv)>5 else "../brains"
for d in("src/core","src/brains"): os.makedirs(d,exist_ok=True)
for f in("match.h","bot.h","brain.h"): shutil.copy("../core/"+f,"src/core/"+f)
subprocess.run([sys.executable,"togpu.py"],check=True)
for t in("c3","c6"): shutil.copy(f"{weights}/{t}.weights","gpu/")
b=io.BytesIO(); t=tarfile.open(fileobj=b,mode="w:gz")
def plain(x): x.uname=x.gname=""; return x
t.add("gpu",filter=plain); t.close(); z=base64.b64encode(b.getvalue()).decode()
code=f'''import base64,io,tarfile,subprocess
tarfile.open(fileobj=io.BytesIO(base64.b64decode("{z}"))).extractall("/tmp/cf",filter="data")
subprocess.run("nvcc -std=c++17 -O3 -w --expt-relaxed-constexpr --extended-lambda -DNEURONS={neurons} -I/tmp/cf/gpu -o /tmp/cf/league /tmp/cf/gpu/league.cu",shell=True,check=True)
subprocess.run("/tmp/cf/league {hours} {pairs} /tmp/cf/gpu 2>&1 | tee league.log",shell=True,check=True,cwd="/kaggle/working")
'''
d="../build/push-"+name
os.makedirs(d,exist_ok=True); open(d+"/run.py","w").write(code)
user=json.load(open(os.path.expanduser("~/.kaggle/kaggle.json")))["username"]
json.dump({"id":f"{user}/{name}","title":name,"code_file":"run.py","language":"python","kernel_type":"script","is_private":True,"enable_gpu":True,"enable_internet":False,"dataset_sources":[],"competition_sources":[],"kernel_sources":[]},open(d+"/kernel-metadata.json","w"))
subprocess.run(["kaggle","kernels","push","-p",d,"--accelerator","NvidiaTeslaT4"])
