"""Offline tests for the saved bundle. Run with python3 -B test_bundle.py."""
import json
import unittest
from copy import deepcopy
from math import gcd

import bundle


class BundleTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        js = (bundle.HERE / "snapshots.js").read_text(encoding="utf-8")
        cls.data = json.loads(js.split("window.SNAPSHOTS = ", 1)[1].removesuffix(";\n"))

    def test_round_trip(self):
        self.assertEqual((bundle.HERE / "snapshots.js").read_bytes(), bundle.build())
        self.assertEqual(set(self.data), set(bundle.SOURCES))

    def test_published_range(self):
        data = self.data["p4-20m"]
        self.assertEqual((data["distinct_tops"], data["alternatives"]), (813713, 854526))
        self.assertEqual(data["zero_root_tops"], list(bundle.THREE))
        self.assertEqual(data["shapes"]["primitive"], 92026 + len(bundle.THREE))
        self.assertEqual(data["shapes"]["distinct_rays"], 92032)
        self.assertEqual(data["shared_child"]["root"], 1285200)
        self.assertEqual(data["shared_child"]["distinct_parents"], 54)
        self.assertEqual(data["examples"]["isolated_split"], 279553)
        self.assertEqual(len(data["rules"]["18590607"]), 6)

    def test_lift(self):
        data = self.data["p4-16m"]
        self.assertEqual((data["distinct_tops"],data["alternatives"]), (636272,667018))
        hub = data["shared_child"]
        self.assertEqual((hub["root"],hub["distinct_parents"]), (1951600,50))
        shapes = data["shapes"]
        self.assertEqual(shapes["primitive"], 73442)
        self.assertEqual(shapes["distinct_rays"], 73442)
        self.assertEqual(shapes["square_components"], 0)
        near = shapes["closest"]
        self.assertEqual(near["top"], 14314293)
        self.assertIn(near["roots"],data["rules"][str(near["top"])])
        a,b,c,d=near["roots"]
        self.assertEqual(abs(d*d+a*a-b*b-c*c), near["delta"])

    def test_examples(self):
        data = self.data["p4-14m"]
        rules = data["rules"]
        self.assertEqual(rules["5463"], [[410, 1412, 3910, 5055]])
        self.assertEqual(rules["1412"], [[120, 480, 1088, 1260]])
        self.assertEqual([gcd(5640243, *row) for row in rules["5640243"]], [3, 1, 49, 7, 427])
        self.assertEqual(rules["325193"][0].count(244580), 2)
        self.assertEqual(rules["12197457"][0][0], 0)
        self.assertNotIn("12197457", self.data["p4-12m"]["rules"])
        self.assertEqual(data["shared_child"]["distinct_parents"], 47)
        self.assertEqual(len(data["shared_child"]["sample"]), 5)
        leaves = [x for child in rules["124609"][0] for x in rules[str(child)][0]]
        self.assertEqual((len(leaves), len(set(leaves))), (16, 10))
        self.assertEqual(sum(x**4 for x in leaves), 124609**4)

    def test_reject_bad_snapshots(self):
        name = "p4-14m"
        invalid = {case: deepcopy(self.data[name]) for case in
                   ("unsorted", "sum", "duplicate", "path", "sample")}
        invalid["unsorted"]["rules"]["5463"][0].reverse()
        invalid["sum"]["rules"]["1412"][0][0] += 1
        invalid["duplicate"]["rules"]["31127"] *= 2
        invalid["path"]["deepest_path"].pop()
        invalid["sample"]["shared_child"]["sample"].pop()
        for case, data in invalid.items():
            with self.subTest(case=case), self.assertRaises(ValueError):
                bundle.validate(name, data)
        with self.assertRaises(ValueError):
            bundle.safe_integer(str(2**53))


if __name__ == "__main__":
    unittest.main()
