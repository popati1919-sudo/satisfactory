import json
import tempfile
import time
import unittest
import os
from pathlib import Path
from server import snapshot, queue_command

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
class CommandTests(unittest.TestCase):
    def test_command_validation(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"status.json"
            data={"mode":"live","controls":True,"session":"abc","machines":[{"key":"machine"}]}
            with self.assertRaises(ValueError): queue_command(p,data,"delete","machine")
            with self.assertRaises(ValueError): queue_command(p,data,"pause","machine")
            with self.assertRaises(ValueError): queue_command(p,data,"repair","other")
            ident=queue_command(p,data,"repair","machine")
            saved=json.loads(p.with_name("command.json").read_text())
            self.assertEqual(saved["id"],ident)
            self.assertEqual(saved["session"],"abc")
            with self.assertRaises(ValueError): queue_command(p,data,"event","")
    def test_offline(self):
        with self.assertRaises(ValueError): queue_command(Path("missing"),{"mode":"offline"},"event","")
if __name__=="__main__":
    unittest.main()
