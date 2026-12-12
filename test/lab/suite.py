#!/usr/bin/env python3
"""Bounded qualification matrix; keep every run's raw result, including failures."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
# Keep workload definitions stable across candidates; compare like with like.
def matrix(profile):
    yield "baseline", ["--nodes","2","--topology","line","--rate","1","--ticks","100"]
    yield "baseline-repeat", ["--nodes","2","--topology","line","--rate","1","--ticks","100"]
    sizes = [10,100] if profile == "smoke" else [10,50,100,250,500,1000]
    for n in sizes:
        yield "startup-%d"%n, ["--nodes",str(n),"--rate","0","--ticks","3","--drain-ticks","20"]
        yield "grid-%d"%n, ["--nodes",str(n),"--rate","1","--ticks","50"]
    for rate in ([1,10] if profile == "smoke" else [1,5,10,25,50,100]):
        yield "load-%d"%rate, ["--nodes","100","--topology","random","--rate",str(rate),"--ticks","50"]
    for kind in ("line","ring","star"):
        yield kind, ["--nodes","100","--topology",kind,"--rate","1","--ticks","50"]
    yield "partition", ["--nodes","100","--scenario","partition","--rate","2","--ticks","90"]
    yield "churn", ["--nodes","100","--scenario","churn","--rate","2","--ticks","90"]
    yield "retained-churn", ["--nodes","100","--scenario","retained-churn","--rate","2","--ticks","90"]
    yield "loss-delay", ["--nodes","100","--loss",".05","--delay-ms","20","--tick-ms","10","--rate","2","--ticks","200"]
    if profile != "smoke":
        yield "overload-500", ["--nodes","500","--topology","random","--rate","50","--ticks","50"]
        yield "long-virtual", ["--nodes","100","--rate",".1","--tick-ms","1000","--ticks","86400","--max-messages","1000000"]

# Preserve failed and timed-out cases; do not convert them to passes.
def main():
    p=argparse.ArgumentParser()
    p.add_argument("--profile",choices=["smoke","full"],default="smoke")
    p.add_argument("--output",required=True)
    p.add_argument("--timeout",type=int,default=300)
    a=p.parse_args()
    out=Path(a.output)
    out.mkdir(parents=True,exist_ok=False)
    summary=[]
    deterministic=None
    for name,args in matrix(a.profile):
        cmd=[sys.executable,str(HERE/"bench.py"),*args]
        try:
            r=subprocess.run(cmd,capture_output=True,text=True,timeout=a.timeout)
            (out/(name+".stderr")).write_text(r.stderr)
            (out/(name+".json")).write_text(r.stdout)
            if not r.stdout.strip():
                raise ValueError("no JSON, exit=%d, stderr=%s" % (r.returncode, r.stderr[-4000:]))
            result=json.loads(r.stdout)
            counts=result["counts"]
            baseline_ok=True
            if name.startswith("baseline"):
                baseline_ok=counts["offered"]>0 and result["delivery_ratio"]==1 and counts["pending_frames_at_end"]==0 and counts["rx_bytes_at_end"]==0
                snapshot=(counts,result["latency_histogram_ms"],result["manifest"]["binary_sha256"])
                if deterministic is None:
                    deterministic=snapshot
                else:
                    baseline_ok=baseline_ok and snapshot==deterministic
            if name.startswith("startup"):
                baseline_ok=counts["tx_frames"]>=result["config"]["nodes"]
            summary.append({"case":name,"exit":r.returncode,"integrity_ok":result["integrity_ok"],
                            "baseline_ok":baseline_ok,"delivery_ratio":result["delivery_ratio"],
                            "counts":counts,"wall_s":result["simulation_wall_seconds"],
                            "p95_ms":result["latency_ms"]["p95"],"manifest":result["manifest"]})
        except (subprocess.TimeoutExpired, ValueError, KeyError) as e:
            summary.append({"case":name,"error":str(e)})
        (out/"summary.json").write_text(json.dumps(summary,indent=2))
        print(name, json.dumps(summary[-1]),flush=True)
    passed=all(row.get("exit")==0 and row.get("integrity_ok") and row.get("baseline_ok") for row in summary)
    (out/"decision.json").write_text(json.dumps({"laboratory_integrity_gate":passed,
        "release":"HOLD","reason":"Capacity/recovery thresholds not approved; 24h wall-clock endurance and independent target evidence outstanding."},indent=2))
    return 0 if passed else 1
if __name__=="__main__":
    raise SystemExit(main())
