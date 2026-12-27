import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


class HooksTest(unittest.TestCase):
    def test_every_list_of_hooks_is_the_same(self):
        python = re.search(r"HOOKS = \((.*?)\)", (ROOT / "tools" / "lift.py").read_text(), re.S)[1]
        recompiler = re.search(r"hooks\w*\[\w*\] = \{(.*?)\};", (ROOT / "recomp" / "output.c").read_text(), re.S)[1]
        runtime = re.findall(r"X\((\w+)\)", (ROOT / "runtime" / "hook_list.h").read_text().split("\\\n", 1)[1])
        self.assertEqual(re.findall(r'"(\w+)"', python), runtime)
        self.assertEqual(re.findall(r'"(\w+)"', recompiler), runtime)


if __name__ == "__main__":
    unittest.main()
