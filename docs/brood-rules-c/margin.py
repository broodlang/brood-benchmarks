import subprocess, os
S=os.path.dirname(os.path.abspath(__file__)); R=os.path.dirname(os.path.dirname(S))
rows=[("loop",30000000,240000000,210e6,"iteration"),("matmul",175,350,350**3-175**3,"inner step"),("nbody",50000,400000,350000*20,"pair interaction")]
def cmd(l,r):
    return {"brood":["brood",f"{R}/bench/brood/{r}.blsp"],"br":[f"{S}/{r}_br"],
            "dotnet":[f"{R}/bench/dotnet/publish/brood-bench",r],"c":[f"{R}/bench/c/build/{r}"]}[l]
def run(l,r,n):
    env=dict(os.environ,BENCH_N=str(n),BROOD_TIER="2"); env.pop("BROOD_CONTRACTS",None)
    p=subprocess.run(["perf","stat","-x,","-e","instructions:u,cycles:u"]+cmd(l,r),env=env,capture_output=True,text=True,cwd=R)
    v=[int(x.split(",")[0]) for x in p.stderr.strip().splitlines()[-2:]]; return v
print(f"{'row':8s} {'unit':17s} {'brood':>8s} {'rules-C':>8s} {'.net':>8s} {'c':>8s}   (marginal instructions per unit; cycles per unit below)")
for r,n1,n2,units,what in rows:
    m={}
    for l in("brood","br","dotnet","c"):
        a=run(l,r,n1); b=run(l,r,n2); m[l]=((b[0]-a[0])/units,(b[1]-a[1])/units)
    print(f"{r:8s} {what:17s} "+" ".join(f"{m[l][0]:8.1f}" for l in m))
    print(f"{'':8s} {'  cycles':17s} "+" ".join(f"{m[l][1]:8.1f}" for l in m),flush=True)
