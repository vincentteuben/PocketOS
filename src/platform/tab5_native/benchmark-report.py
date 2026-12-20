#!/usr/bin/env python3
"""Parse measured Tab5 UART logs. Never label host timings as ESP32 timings."""
import argparse
import json
import re
from pathlib import Path

ROT = re.compile(r"ROTATE_BENCH r=(90|180|270) cpu_us=(\d+) ppa_us=(\d+)")
OP = re.compile(r"PPA_(FILL|BLIT)_BENCH cpu_us=(\d+) ppa_us=(\d+) verified=([01])")
PRESENT = re.compile(r"PRESENT count full=(\d+) partial=(\d+) ppa=(\d+) avg_full_us=(\d+) avg_partial_us=(\d+)")
BOOT = "PocketOS native ESP-IDF boot; no RAITH or Arduino"

def parse(log):
    if "HOST ONLY" in log or BOOT not in log:
        raise ValueError("not a native Tab5 serial capture")
    if log.count(BOOT)!=1:
        raise ValueError("use one complete boot capture per measurement")
    timings = {}
    def record(name,cpu,ppa,verified):
        cpu,ppa=int(cpu),int(ppa)
        # 0 us may be below timer resolution. Never divide by zero.
        timings[name] = dict(cpu_us=cpu,ppa_us=ppa,verified=bool(verified),
                             speedup=round(cpu/ppa,3) if cpu and ppa and verified else None)
    for r,cpu,ppa in ROT.findall(log):
        record("rotate-"+r,cpu,ppa,True)
    for op,cpu,ppa,verified in OP.findall(log):
        record(op.lower(),cpu,ppa,verified=="1")
    rows = PRESENT.findall(log)
    present = []
    for row in rows:
        f,p,a,fu,pu=map(int,row)
        if a>f or (f==0 and fu) or (p==0 and pu):
            raise ValueError("invalid presentation counters")
        present.append(dict(full=f,partial=p,ppa=a,avg_full_us=fu,avg_partial_us=pu))
    expected={"rotate-90","rotate-180","rotate-270","fill","blit"}
    fallback="PPA self-check failed" in log or "PPA benchmark failed" in log
    complete=expected==set(timings) and all(t["verified"] and t["cpu_us"]>0 and t["ppa_us"]>0 for t in timings.values()) and not fallback
    return dict(timings=timings,present=present[-1] if present else None,ppa_complete=complete,
                fallback_reported=fallback,notice="Presentation latency is not measured end-to-end FPS.")

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("log",type=Path)
    parser.add_argument("--require-ppa",action="store_true")
    args=parser.parse_args()
    report=parse(args.log.read_text(errors="replace"))
    print(json.dumps(report,indent=2))
    if args.require_ppa and not report["ppa_complete"]:
        raise SystemExit(1)

if __name__=="__main__":
    main()
