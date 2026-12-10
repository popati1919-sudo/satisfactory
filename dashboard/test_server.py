import json
import tempfile
import time
import unittest
import os
from pathlib import Path
from server import snapshot

class SnapshotTests(unittest.TestCase):
    def test_demo(self):
        self.assertEqual(snapshot(Path("missing"),True)["mode"],"demo")
    def test_missing(self):
        self.assertEqual(snapshot(Path("missing"))["mode"],"offline")
    def test_live_stale_and_malformed(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"status.json"
            p.write_text(json.dumps({"mode":"live","machines":[]}))
            self.assertEqual(snapshot(p)["mode"],"live")
            os.utime(p,(time.time()-60,time.time()-60))
            self.assertEqual(snapshot(p)["mode"],"offline")
            p.write_text("{")
            self.assertEqual(snapshot(p)["mode"],"offline")
if __name__=="__main__":
    unittest.main()
