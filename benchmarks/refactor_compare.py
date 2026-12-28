#!/usr/bin/env python3
"""Interleaved native fixture A/B performance measurement for Blood refactors."""
import argparse, importlib.util, json, os, platform, statistics, subprocess, tempfile
from pathlib import Path

def load_driver():
    path=Path(__file__).resolve().parents[1]/"tests"/"visual_baseline.py"
    spec=importlib.util.spec_from_file_location("visual_baseline",path)
    mod=importlib.util.module_from_spec(spec);spec.loader.exec_module(mod);return mod

def summarize(samples):
    return {k:{"median":round(statistics.median(s[k] for s in samples),3),
               "min":round(min(s[k] for s in samples),3),"max":round(max(s[k] for s in samples),3)}
            for k in samples[0]}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before",type=Path);parser.add_argument("after",type=Path)
    parser.add_argument("--fixtures",type=Path,required=True)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--repeat",type=int,default=7)
    parser.add_argument("--suite",choices=("runner-settings","representative","settings-designer"),default="runner-settings")
    parser.add_argument("--cc",default=os.environ.get("CC","cc"))
    a=parser.parse_args()
    if not 3<=a.repeat<=30:parser.error("--repeat must be 3..30")
    binaries={"before":a.before.resolve(),"after":a.after.resolve()}
    driver=load_driver();root=a.fixtures.resolve()
    env,base,shot,mixed,history=driver.prepare(root)
    kinds=("panel","runner-empty","runner-results","runner-command","runner-context","settings-search")
    if a.suite=="settings-designer":
        kinds=("settings-constructor","settings-themes","settings-wallpaper","settings-wallpaper-advanced","settings-profile","settings-places")
    if a.suite=="representative":
        kinds+=("taskbar","task-drag-retarget","start-home","start-all","start-search","settings-dropdown","tray-menu","tray-overflow","tray-tooltip")
    cases=[c for c in driver.matrix() if c["name"] in {f"{kind}-{scale}x" for scale in (1,2) for kind in kinds}]
    if len(cases)!=len(kinds)*2:raise SystemExit(f"expected {len(kinds)*2} comparable cases, found {len(cases)}")
    results={}
    with tempfile.TemporaryDirectory(prefix="sangui-refactor-compare-") as d:
        helper=Path(d)/"measure";target=Path(d)/"frame.png"
        subprocess.run([a.cc,"-O2",str(Path(__file__).with_name("measure.c")),"-o",str(helper)],check=True)
        for case in cases:
            cfg=base.format(theme=case.get("theme","Sangui"),material=case.get("material","Soft"))+case.get("config","")
            driver.write(root/"config"/"sangui"/"config.ini",cfg)
            argv=[v.replace("{shot}",str(shot)).replace("{mixed}",str(mixed)) for v in case["args"]]
            samples={k:[] for k in binaries}
            def measure(k):
                p=subprocess.run([str(helper),str(binaries[k]),*argv,str(target)],env=env,check=True,capture_output=True,text=True,timeout=20)
                return json.loads(p.stdout)
            for k in binaries:measure(k)
            for i in range(a.repeat):
                for k in (("before","after") if i%2==0 else ("after","before")):samples[k].append(measure(k))
            results[case["name"]]={k:{"summary":summarize(v),"samples":v} for k,v in samples.items()}
    report={"machine":platform.machine(),"kernel":platform.release(),"method":"one warmup per binary then alternating fresh subprocess via wait4; same deterministic native PNG fixtures, includes startup/PNG encoding; not live latency/PSS","fixture_root":str(root),"repeats":a.repeat,
            "binaries":{k:{"path":str(v),"bytes":v.stat().st_size,"ldd":[l.strip().split(" (0x")[0] for l in subprocess.check_output(["ldd",v],text=True).splitlines()]} for k,v in binaries.items()},"results":results}
    a.output.write_text(json.dumps(report,indent=2)+"\n")
    for name,pair in results.items():
        key=next(k for k in pair["before"]["summary"] if "rss" in k)
        print(name,key,pair["before"]["summary"][key]["median"],"->",pair["after"]["summary"][key]["median"])
if __name__=="__main__":main()
