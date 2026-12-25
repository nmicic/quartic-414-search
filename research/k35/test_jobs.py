#!/usr/bin/env python3
import contextlib
from io import BytesIO, StringIO
from types import SimpleNamespace
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import jobs
from reference import MR_SEED


class JobTests(unittest.TestCase):
    def test_persistent_protocol(self):
        spec = [100,200,1,3]
        def request(response):
            p = SimpleNamespace(stdin=BytesIO(),stdout=BytesIO(response))
            result = jobs.serve_cell(p,spec)
            self.assertEqual(p.stdin.getvalue(),b"100 200 1 3\n")
            return result
        reply = request(b"row\ndone 100 200 1 3 counters\n")
        self.assertEqual((reply.stdout,reply.stderr),(b"row\n",b"counters\n"))
        with self.assertRaisesRegex(ValueError,"wrong worker"):
            request(b"done 100 200 1 4 counters\n")
        with self.assertRaisesRegex(ValueError,"truncated"):
            request(b"done 100 200 1 3 counters")
        with self.assertRaisesRegex(RuntimeError,"stopped"):
            request(b"row\n")

    def test_signed(self):
        a,b,c,d,e = MR_SEED
        t = (e-a)//27
        row = (a,*sorted((b,c,d)),e)
        line = ",".join(map(str,row))+"\n"
        self.assertEqual(jobs.rows(line,[e,e,t,t]),[row])
        for data, spec in [(line*2,[e,e,t,t]),(line,[e,e,t-1,t-1]),
                           (line,[1,e-1,t,t]),("1,2,3,4,5",[1,5,1,1])]:
            with self.assertRaises(ValueError):
                jobs.rows(data,spec)

    @patch.object(jobs.subprocess,"run")
    def test_restart(self, run):
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(StringIO()):
            dest = Path(tmp)
            args = [Path(sys.executable),dest,1,1000,10]
            counters = b"k35 pairs=2 progressions=3 candidates=7 survivors=1 count="
            ok = subprocess.CompletedProcess([],0,b"",counters+b"0")
            run.side_effect = [subprocess.CompletedProcess([],0,b"",counters+b"1")]
            with self.assertRaisesRegex(ValueError,"inconsistent"):
                jobs.execute(*args)
            self.assertFalse((dest/"t000000001.json").exists())
            run.reset_mock()
            run.side_effect = [ok,subprocess.TimeoutExpired("worker",2)]
            self.assertEqual(jobs.execute(*args,seconds=2),124)
            self.assertFalse((dest/"solutions.csv").exists())
            with self.assertRaisesRegex(ValueError,"missing"):
                jobs.execute(*args,audit=True)
            run.side_effect = [ok]
            self.assertEqual(jobs.execute(*args),0)
            self.assertEqual(jobs.execute(*args,audit=True),0)
            self.assertEqual(run.call_count,3)
            with self.assertRaisesRegex(ValueError,"changed"):
                jobs.execute(*args[:-1],11)
            cell = dest/"t000000001.json"
            cell.write_bytes(cell.read_bytes().replace(b"pairs=2",b"pairs=3"))
            with self.assertRaisesRegex(ValueError,"corrupt"):
                jobs.execute(*args)


if __name__=="__main__":
    unittest.main()
