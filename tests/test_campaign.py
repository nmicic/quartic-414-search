#!/usr/bin/env python3
"""Exercise a hard interruption, resume, integrity failures and stage merging."""
import argparse
from pathlib import Path
import os
import signal
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--gpu", action="store_true")
args = parser.parse_args()
build = ROOT/"build"/"gpu"
binary = build/("spill" if args.gpu else "emu414")
env = {k:v for k,v in os.environ.items() if not k.startswith("Q414_")}
env["OMP_NUM_THREADS"] = "4"
with tempfile.TemporaryDirectory() as tmp:
    dest = Path(tmp)
    cmd = [sys.executable,"-B",ROOT/"src"/"cuda"/"campaign.py",binary,dest,
           "--lo","1","--chunk","5000","--stage","32000","3","--stage","60000","2"]
    if not args.gpu:
        cmd.append("--cpu-test")
    first = dest/"1-32000"/"band-2"/"1.json"
    with subprocess.Popen(cmd,stdout=subprocess.PIPE,text=True,env=env,start_new_session=True) as p:
        for line in p.stdout:
            if line.startswith("saved "):
                os.killpg(p.pid,signal.SIGKILL)
                break
        if p.wait()!=-signal.SIGKILL or not first.exists():
            raise RuntimeError("interruption test failed")
        # Wait for the worker's inherited lock to close before restarting.
        p.stdout.read()
    before = first.stat().st_mtime_ns
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, env=env)
    if before!=first.stat().st_mtime_ns:
        raise RuntimeError("repeated a committed interval")
    # Compare the resumed grid to a single native CPU band, not just another
    # compilation of kernel.hpp. Also pin both results to the published rows.
    with (ROOT/"data"/"primitive-20m.csv").open("rb") as src:
        header = next(src)
        published = bytearray(header)
        for line in src:
            if int(line.rsplit(b",", 1)[1]) > 60000:
                break
            published.extend(line)
    resumed = bytearray(header)
    for lo,hi in [(1,32000),(32001,60000)]:
        data = (dest/f"{lo}-{hi}"/"solutions.csv").read_bytes()
        if not data.startswith(header):
            raise RuntimeError("bad campaign CSV header")
        resumed.extend(data[len(header):])
    if resumed != published:
        raise RuntimeError("resumed campaign differs from the catalog")
    for worker in (build.parent/"band414", build/"emu414"):
        ref = subprocess.run([worker,"60000","1","0","1","60000"],
                             check=True,capture_output=True,env=env)
        if published != ref.stdout:
            raise RuntimeError(f"{worker.name} differs from the catalog")
    again = subprocess.run(cmd,check=True,capture_output=True,env=env)
    if b"saved " in again.stdout:
        raise RuntimeError("unnecessary work on completed plan")
    bad = subprocess.run([*cmd,"--chunk","9999"],capture_output=True,env=env)
    if not bad.returncode or b"settings or binary changed" not in bad.stderr:
        raise RuntimeError("changed plan not rejected")
    first.write_bytes(first.read_bytes().replace(b'"lo":"1"',b'"lo":"2"'))
    bad = subprocess.run(cmd,capture_output=True,env=env)
    if not bad.returncode or b"receipt checksum" not in bad.stderr:
        raise RuntimeError("corruption not rejected")
    print("PASS: kill, resume, native CPU and emulation vs catalog, no-op restart, plan change, corrupt receipt")
