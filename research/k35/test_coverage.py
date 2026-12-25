"""Check the published ledger, not the underlying GPU computations."""
import csv
from pathlib import Path
import unittest

from reference import holder_limit


class CoverageTests(unittest.TestCase):
    def test_completed_prefix(self):
        path = Path(__file__).with_name("coverage-31bit.csv")
        with path.open(newline="") as src:
            rows = list(csv.DictReader(src))
        end = cells = candidates = survivors = 0
        self.assertEqual(len(rows), 85)
        for row in rows:
            lo, hi, tmax, chunk, size = (int(row[key]) for key in
                                        ("lo", "hi", "tmax", "chunk", "cells"))
            with self.subTest(lo=lo, hi=hi):
                self.assertEqual(lo, end + 1)
                self.assertLessEqual(lo, hi)
                self.assertEqual(tmax, holder_limit(hi))
                self.assertGreater(chunk, 0)
                self.assertEqual(size, (tmax + chunk - 1) // chunk)
                self.assertEqual(int(row["hits"]), 0)
                for key in ("binary_sha256", "receipts_sha256"):
                    self.assertRegex(row[key], r"^[0-9a-f]{64}$")
                for key in ("pairs", "progressions", "survivors"):
                    self.assertTrue(0 <= int(row[key]) <= int(row["candidates"]))
            end = hi
            cells += size
            candidates += int(row["candidates"])
            survivors += int(row["survivors"])
        self.assertEqual((end, cells), (2_150_000_000, 1_429_123))
        self.assertEqual(candidates, 2_016_155_901_955_861_417)
        self.assertEqual(survivors, 6_068_444_816_887)
