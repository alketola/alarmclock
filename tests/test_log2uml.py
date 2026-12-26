import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
from log2uml import parse, to_plantuml  # noqa: E402

LOG = """boot noise
#T,1,1000,S,Input,UI,KEY
#T,1,1040,R,Input,UI,KEY
#T,2,2000,S,UI,Display,SCREEN
#T,3,3000,S,UI,Net,SYNC_NOW
#T,3,3001,F,UI,Net,SYNC_NOW
#T,broken
#D,2
""".splitlines()


class Log2UmlTest(unittest.TestCase):
    def test_arrows(self):
        text = to_plantuml(*parse(LOG))
        self.assertIn("Input -> UI : KEY #1 @0.0ms +40us", text)
        self.assertIn("UI ->o Display : SCREEN #2 @1.0ms (not received)", text)
        self.assertIn("UI ->x Net : SYNC_NOW #3 @2.0ms (queue full)", text)
        self.assertIn("2 trace records were dropped", text)

    def test_noise_before_record(self):
        messages, _ = parse(["\x00\ufffd#T,1,10,S,Net,UI,NET_CONFIG"])
        self.assertEqual(messages[0]["type"], "NET_CONFIG")

    def test_exclude(self):
        self.assertNotIn("SCREEN", to_plantuml(*parse(LOG), exclude={"SCREEN"}))

    def test_reboot_reuses_numbers(self):
        messages, _ = parse(LOG + ["#T,1,50,S,Clock,UI,CLOCK_STATE", "#T,1,60,R,Clock,UI,CLOCK_STATE"])
        self.assertEqual([m["received"] for m in messages if m["seq"] == 1], [1040, 60])


if __name__ == "__main__":
    unittest.main()
