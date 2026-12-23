"""Offline tests. Run python -B tests/test_community_catalog.py."""
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import community_catalog as cc

OBJECT = "0000000000000001 0 0 0 0 0 0 0 1 1 255 0 0 1"
THEME = "accent=00E7BAFF\naccent2=4276FFFF"
CHAOS = "interval=15\nswitches=10010"


def pack(kind, payload, title="Night"):
    return f"# Mango preset\nformat=MANGO1\nauthor=Player\ntype={kind}\ntitle={title}\n{payload}\n"


class CatalogTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.catalog = Path(temp.name) / "catalog.txt"
        self.source = Path(temp.name) / "sample.mango"
        self.catalog.write_text("# existing\n", encoding="utf-8")
        network = patch.object(cc.http.client, "HTTPSConnection", autospec=True)
        self.http = network.start()
        self.addCleanup(network.stop)

    def put(self, text, issue=1, author=None):
        self.source.write_bytes(text.encode())
        cc.add(self.catalog, self.source, issue, author)

    def test_supported_formats(self):
        rows = {
            "theme": THEME,
            "challenge": "event=Survive Chaos",
            "chaos": CHAOS,
            "guns": "guns=298D4E30,5875B5DC\ndrawn=298D4E30\nmod.298D4E30=0000FFFA",
            "look": "look=jason|look:25,-000000AB,=00000008:00000009",
            "form": "model=a_c_alligator_01",
            "scene": f"count=1\nobject.0={OBJECT}\nobject.0.path.0=1 2 3",
            "car": "build=Boss|bison|0000000000000001|00000000|00000000|0.00|A:B,C:D|123",
        }
        for issue, (kind, payload) in enumerate(rows.items(), 1):
            self.put(pack(kind, payload), issue)
        text = self.catalog.read_text()
        self.assertIn("# existing\n", text)
        self.assertEqual(len(rows) - 1, text.count("\n---\n"))
        self.assertEqual(set(rows), {p["type"] for p in cc.parse_catalog(text)})
        self.http.assert_not_called()

    def test_form_model_limits(self):
        self.put(pack("form", "model=" + "X_21" * 16))
        before = self.catalog.read_bytes()
        for value in ("", "model=", "model=" + "x" * 65, "model=../test", "model=é",
                      "model=not a name", "model=a_c_alligator_01\nscript=x"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                self.put(pack("form", value, "Invalid"), 2)
        self.assertEqual(before, self.catalog.read_bytes())
        self.http.assert_not_called()

    def test_custom_challenge(self):
        trial = "event=Car Roulette\nduration=120\nmodifiers=11"
        self.put(pack("challenge", trial))
        before = self.catalog.read_bytes()
        for value in ("duration=0", "duration=601", "duration=33", "duration=15.0",
                      "modifiers=abc", "modifiers=100", "modifiers=21"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                self.put(pack("challenge", "event=Hot Feet\n"+value, "Invalid"), 2)
        self.assertEqual(before, self.catalog.read_bytes())
        self.http.assert_not_called()

    def test_invalid_input_never_written(self):
        cases = [
            ("theme", THEME + "\nissue=4"), ("theme", THEME + "\nvotes=9"),
            ("theme", THEME + "\nrun=script"), ("theme", THEME + "\ntitle=again"),
            ("theme", THEME + "\n---\n" + pack("chaos", CHAOS)), ("theme", THEME + "\0"),
            ("theme", THEME + "\ndescription=" + "é" * 85),
            ("fusion", "base=bison\ncount=1\nmodel1=seashark\nroll1=-181"),
            ("fusion", "base=bison\ncount=1\nmodel1=unknown_vehicle"),
            ("chaos", "interval=14\nswitches=10100"), ("chaos", "interval=120\nswitches=10002"),
            ("scene", f"count=1\nobject.0={OBJECT.replace('255 0', '255 1')}"),
            ("scene", f"count=1\nobject.0={OBJECT}\nobject.0.path.0=NaN 2 1"),
            ("guns", "guns=00000001,00000001"), ("guns", "guns=298D4E30\nmod.00000010=-"),
            ("car", "build=bad|bison|0000000000000001|00000000|00000000|nan||"),
            ("look", "look=jason|look:2049"), ("challenge", "event=Run Script"),
        ]
        before = self.catalog.read_bytes()
        for kind, body in cases:
            with self.subTest(kind=kind, body=body), self.assertRaises(ValueError):
                self.put(pack(kind, body))
        self.assertEqual(before, self.catalog.read_bytes())
        self.http.assert_not_called()

    def test_for_review_only(self):
        local = pack("theme", THEME).replace("author=Player", "author=Local")
        with self.assertRaises(ValueError):
            self.put(local)
        self.put(local, 10, "Alex")
        before = self.catalog.read_bytes()
        for author, issue in [("alex", 11), ("Different", 10), ("Bad\nKey", 11), ("Name", -4)]:
            with self.assertRaises(ValueError):
                self.put(local, issue, author)
        self.assertEqual(before, self.catalog.read_bytes())
        self.http.assert_not_called()

    def test_limits(self):
        text = "\n---\n".join(pack("theme", THEME, str(i)) for i in range(80))
        self.assertEqual(len(cc.parse_catalog(text)), 80)
        with self.assertRaises(ValueError):
            cc.parse_catalog(text + "---\n" + pack("theme", THEME, "another"))
        with self.assertRaises(ValueError):
            cc.parse_catalog(text + "#x\n" * 90000)
        with self.assertRaises(ValueError):
            self.put(pack("theme", THEME) + "#x\n" * 45000)

    def test_refresh_anonymous_positive_votes_only(self):
        self.put(pack("theme", THEME), 17)
        self.put(pack("chaos", CHAOS), 22)
        conn = self.http.return_value
        response = conn.getresponse.return_value
        response.status = 200
        response.read.return_value = json.dumps({
            "number": 17, "reactions": {"+1": 24, "-1": 7, "total_count": 31}}).encode()
        cc.refresh(self.catalog, 17)
        self.http.assert_called_once_with("api.github.com", timeout=10)
        self.assertEqual(conn.request.call_args.args, ("GET", "/repos/Lorkydey/MangoMenu/issues/17"))
        self.assertNotIn("Authorization", conn.request.call_args.kwargs["headers"])
        self.assertEqual([p.get("votes") for p in cc.parse_catalog(self.catalog.read_text())], ["24", None])
        response.read.return_value = b'{"number":17,"reactions":{"+1":6}}'
        cc.refresh(self.catalog, 17)
        self.assertEqual(cc.parse_catalog(self.catalog.read_text())[0]["votes"], "6")
        before = self.catalog.read_bytes()
        response.read.side_effect = [b'{"number":17,"reactions":{"+1":3}}', b'{"number":22,"pull_request":{}}']
        with self.assertRaises(ValueError):
            cc.refresh(self.catalog)
        self.assertEqual(before, self.catalog.read_bytes())
        response.status = 403
        with self.assertRaises(ValueError):
            cc.refresh(self.catalog)
        self.assertEqual(before, self.catalog.read_bytes())

    def test_atomic_save_failure(self):
        before = self.catalog.read_bytes()
        with patch.object(cc.os, "replace", side_effect=OSError("locked")), self.assertRaises(OSError):
            self.put(pack("theme", THEME))
        self.assertEqual(before, self.catalog.read_bytes())
        self.assertEqual({self.catalog, self.source}, set(self.catalog.parent.iterdir()))


if __name__ == "__main__":
    unittest.main()
