#!/usr/bin/env python3
"""Check scaled counts and both CPU audit shards against emulated receipts."""
import csv
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

repo = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(repo))
from src.audit.receipts import audit
from src.common.catalog import published, sha
from src.common.worker import encode

env = {k: v for k, v in os.environ.items() if not k.startswith("Q414_")}
env["OMP_NUM_THREADS"] = "2"


def run(*cmd, error=None):
    p = subprocess.run([sys.executable, "-B", *map(str, cmd)], cwd=repo, env=env,
                       capture_output=True, text=True)
    if error is None:
        if p.returncode:
            raise RuntimeError(f"{cmd} failed:\n{p.stderr}")
    elif not p.returncode or error not in p.stderr:
        raise RuntimeError(f"expected {error!r} from {cmd}, received rc={p.returncode}:\n{p.stderr}")
    return p.stdout


def store(path, result):
    path.write_bytes(encode(dict(result=result, sha256=sha(encode(result)))))


with tempfile.TemporaryDirectory() as tmp:
    directory = Path(tmp)
    gpu = directory / "reference"
    run("src/cuda/campaign.py", "build/gpu/emu414", gpu, "--cpu-test", "--lo", "1",
        "--stage", "12000", "3", "--stage", "24000", "4", "--chunk", "6000")
    # Only the temporary fixture uses CUDA labels. No GPU is exercised here.
    plan = json.loads((gpu / "plan.json").read_bytes())
    plan["backend"] = "cuda"
    template = directory / "fixture-plan.json"
    template.write_bytes(encode(plan))
    (gpu / "plan.json").write_bytes(encode(plan))
    for path in gpu.glob("*/*/*.json"):
        row = json.loads(path.read_bytes())["result"]
        row["header"]["backend"] = "cuda"
        row["plan"] = sha(encode(plan))
        store(path, row)
    gpu_cells = {f.relative_to(gpu) for f in gpu.glob("*/*/*.json")}
    if len(gpu_cells) != 14:
        raise RuntimeError("expected 6 + 8 cells")
    rows = [r for r in published() if r[0] <= 24000]
    audit(gpu, template, rows, csv.writer(io.StringIO()))

    # A valid checksum is not evidence that the scaled count is correct.
    sample = gpu / min(gpu_cells)
    original = sample.read_bytes()
    row = json.loads(original)["result"]
    row["stats"]["scaled"] = str(int(row["stats"]["scaled"]) + 1)
    store(sample, row)
    try:
        audit(gpu, template, rows, csv.writer(io.StringIO()))
    except ValueError as exc:
        if "scaled count mismatch" not in str(exc):
            raise
    else:
        raise RuntimeError("accepted an incorrect scaled count")
    finally:
        sample.write_bytes(original)

    shards = []
    for parity in ("0", "1"):
        cpu = directory / parity
        cmd = ["src/audit/cpu_audit.py", gpu, cpu, parity]
        start = [*cmd, "--run", "build/band414"]
        run(*start, "--complete")
        paths = {f.relative_to(cpu) for f in cpu.glob("*/*/*.json")}
        shards.append(paths)
        first = cpu / min(paths)
        first.unlink()
        run(*cmd, "--complete", error="incomplete comparison")
        run(*start, "--complete")
        if "saved " in run(*start, "--complete"):
            raise RuntimeError("repeated completed CPU intervals")
        original = first.read_bytes()
        row = json.loads(original)["result"]
        row["stats"]["hsum"] = str(int(row["stats"]["hsum"]) + 1)
        store(first, row)
        run(*cmd, error="hsum differs")
        first.write_bytes(original)
        run(*cmd, "--complete")
    if shards[0] & shards[1] or shards[0] | shards[1] != gpu_cells:
        raise RuntimeError("CPU shard gap or overlap")
    print(f"PASS: {len(gpu_cells)} emulated cells; scaled counts, CPU coverage, "
          "missing receipt, resume, no-op restart and probe mismatch")
