"""Checks the Shaolink landing page copy in ShaolinkPage.h.

Run from the repository root: python3 -m unittest tests.test_shaolink_page
"""
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CXX = shutil.which("c++") or shutil.which("g++")

PROGRAM = """
#include <cstdio>
#include "ShaolinkPage.h"
int main() { fputs(SHAOLINK_PAGE, stdout); }
"""


@unittest.skipUnless(CXX, "needs a host C++ compiler")
class ShaolinkPageTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as tmp:
            source = os.path.join(tmp, "page.cpp")
            binary = os.path.join(tmp, "page")
            with open(source, "w") as f:
                f.write(PROGRAM)
            subprocess.run([CXX, "-std=c++17", "-I", ROOT, source, "-o", binary], check=True)
            cls.raw = subprocess.run([binary], check=True, stdout=subprocess.PIPE).stdout
        cls.page = cls.raw.decode("utf-8")

    def test_small_enough_for_lora(self):
        self.assertLessEqual(len(self.raw), 3072)

    def test_logo_is_intact(self):
        rows = [l for l in self.page.splitlines() if "█" in l or "╚" in l]
        self.assertEqual([len(r) for r in rows], [62] * 6)

    def test_links(self):
        # Read more: any node address, as long as it is a complete one
        self.assertRegex(self.page, r"`[0-9a-f]{32}:/page/index\.mu\]")
        self.assertIn("`:/page/admin.mu]", self.page)

    def test_formatting_is_closed(self):
        self.assertEqual(self.page.count("`!") % 2, 0, "unclosed bold")
        self.assertIn("`c", self.page)
        self.assertLess(self.page.index("`c"), self.page.index("`a"), "centering is never reset")


if __name__ == "__main__":
    unittest.main()
