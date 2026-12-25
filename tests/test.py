"""Regression checks; deliberately small enough for a laptop."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from src.common.catalog import parse
from src.cpu.run import BINARY, run


def check(ok, msg):
    if not ok:
        raise AssertionError(msg)


def search(lo, hi, threads=2):
    p = subprocess.run([BINARY, str(lo), str(hi)], env=dict(os.environ, OMP_NUM_THREADS=str(threads)),
                       capture_output=True, check=True)
    return parse(p.stdout, lo, hi)


# Direct positive pair enumeration; no parity or primitive-top shortcuts.
def reference(top):
    from math import gcd
    pairs = {}
    for b in range(1, top):
        for a in range(1, b+1):
            pairs.setdefault(a**4+b**4, []).append((a, b))
    return sorted((top, a, b, c, d)
                  for s, roots in pairs.items()
                  for c, d in roots for a, b in pairs.get(top**4-s, [])
                  if b <= c and gcd(a, b, c, d, top) == 1)


for e in (353, 354, 651, 706):
    check(search(e, e) == reference(e), f"oracle mismatch at {e}")
check(search(31127, 31127) == [(31127, 2260, 4870, 17386, 30335),
                             (31127, 2495, 11998, 16430, 30320)], "two distinct tuples lost")
check(search(422481, 422481) == [], "zero term was included")
check(search(1, 1000, 1) == search(1, 1000, 2), "thread mismatch")
# A single unsplit band must agree with the table-free CPU solver.
band = subprocess.run([BINARY.with_name("band414"), "1000", "1", "0", "1", "1000"],
                      check=True, capture_output=True)
check(parse(band.stdout, 1, 1000) == search(1, 1000), "CPU solvers disagree")
for args in (["0","1"], ["2","1"], ["1","2x"], ["1","-2"], ["1","20000001"]):
    check(subprocess.run([BINARY, *args], capture_output=True).returncode == 2, "bad input accepted")
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    run(1, 706, 353, path)
    run(1, 706, 353, path)
    check(parse((path/"solutions.csv").read_bytes(), 1, 706) == search(1, 706), "merge mismatch")
    (path/"1-353.csv").write_bytes(b"a,b,c,d,e\n")
    try:
        run(1, 706, 353, path)
    except ValueError as exc:
        check("hash" in str(exc), "failed for wrong reason")
    else:
        raise AssertionError("corrupt chunk accepted")
print("tests passed")
