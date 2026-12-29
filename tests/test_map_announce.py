"""Checks MapAnnounce.h against the real Python Reticulum discovery code.

Run from the repository root: python3 -m unittest tests.test_map_announce
Needs a host C++ compiler, the rns package (1.6 or newer), and a previous
PlatformIO build (for the Crypto library sources).
"""
import glob
import os
import shutil
import subprocess
import tempfile
import unittest

try:
    import RNS
    import RNS.Discovery as Discovery
    import RNS.Stamps  # noqa: F401  (new in 1.6)
except ImportError:
    RNS = None

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CXX = shutil.which("c++") or shutil.which("g++")
CRYPTO = next(iter(sorted(glob.glob(os.path.join(ROOT, ".pio/libdeps/*/Crypto")))), None)

PROGRAM = r"""
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "MapAnnounce.h"
using namespace MapAnnounce;
int main(int argc, char** argv) {
  std::string cmd = argv[1];
  if (cmd == "announce") {
    Info i;
    i.transport = true;
    for (int n = 0; n < 16; n++) i.transport_id[n] = n + 200;
    i.version = "1.86"; i.name = argv[2];
    i.latitude = atof(argv[3]); i.longitude = atof(argv[4]); i.has_height = argv[5][0]; i.height = atof(argv[5]);
    i.destination_cost = 23.5; i.path_request_cost = 15.8;
    i.frequency = 869525000; i.bandwidth = 250000; i.sf = 8; i.cr = 5;
    std::string packed = packInfo(i);
    StampSearch s;
    uint8_t seed[32]; for (int n = 0; n < 32; n++) seed[n] = n * 7;
    s.start(packed, seed);
    while (!s.step(100)) {}
    std::string out = appData(packed, s.stamp());
    fwrite(out.data(), 1, out.size(), stdout);
  }
  else if (cmd == "number") {
    double v; if (parseNumber(argv[2], atof(argv[3]), atof(argv[4]), v)) printf("%s", formatNumber(v).c_str()); else printf("bad");
  }
  else if (cmd == "name") printf(validName(argv[2]) ? "ok" : "bad");
  else if (cmd == "due") {
    // uptime_s, announced?, seconds since announce, contents changed?
    printf(announceDue(strtoull(argv[2],0,10)*1000, atoi(argv[3]), strtoull(argv[4],0,10)*1000, atoi(argv[5])) ? "yes" : "no");
  }
}
"""


@unittest.skipUnless(CXX and CRYPTO and RNS, "needs a C++ compiler, rns 1.6 and a PlatformIO build")
class MapAnnounceTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        source = os.path.join(cls.tmp.name, "main.cpp")
        cls.binary = os.path.join(cls.tmp.name, "main")
        with open(source, "w") as f:
            f.write(PROGRAM)
        # Only what SHA256 and HKDF need; the rest of the library wants Arduino
        crypto = [os.path.join(CRYPTO, f) for f in ("SHA256.cpp", "HKDF.cpp", "Hash.cpp", "Crypto.cpp")]
        subprocess.run([CXX, "-std=c++17", "-O2", "-w", "-I", ROOT, "-I", CRYPTO, source, *crypto, "-o", cls.binary], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def run_cpp(self, *args):
        return subprocess.run([self.binary, *map(str, args)], check=True, stdout=subprocess.PIPE).stdout

    def discover(self, app_data):
        found = []
        handler = Discovery.InterfaceAnnounceHandler(callback=found.append)
        identity = RNS.Identity()
        from unittest import mock
        with mock.patch.object(RNS.Reticulum, "interface_discovery_sources", return_value=None), \
             mock.patch.object(RNS.Transport, "hops_to", return_value=1):
            handler.received_announce(bytes(16), identity, app_data)
        return found

    def test_python_reticulum_accepts_the_announce(self):
        app_data = self.run_cpp("announce", "Shaolink Gateway 1", "38.7139", "-9.1334", "45")
        found = self.discover(app_data)
        self.assertEqual(len(found), 1)
        info = found[0]
        self.assertEqual(info["type"], "RNodeInterface")
        self.assertEqual(info["name"], "Shaolink Gateway 1")
        self.assertEqual((info["latitude"], info["longitude"], info["height"]), (38.7139, -9.1334, 45.0))
        self.assertEqual((info["frequency"], info["bandwidth"], info["sf"], info["cr"]), (869525000, 250000, 8, 5))
        self.assertEqual((info["impl_name"], info["version"]), ("microReticulum", "1.86"))
        self.assertIs(info["transport"], True)
        self.assertEqual(info["transport_id"], bytes(range(200, 216)).hex())
        self.assertGreaterEqual(info["value"], 16)
        self.assertEqual((info["dst_cost"], info["pr_cost"]),
                         (RNS.Stamps.quantize_cost(RNS.Transport.DESTINATION_COST), RNS.Stamps.quantize_cost(RNS.Transport.PR_COST)))

    def test_stamp_is_not_the_old_kind(self):
        # Reticulum 1.6 still accepts stamps made with 20 rounds, but only for now
        app_data = self.run_cpp("announce", "Shaolink", "38.7", "-9.1", "0")
        packed, stamp = app_data[1:-32], app_data[-32:]
        self.assertTrue(RNS.Stamps.stamp_valid(stamp, 16, RNS.Identity.full_hash(packed)))

    def test_unset_height_is_left_out(self):
        self.assertIsNone(self.discover(self.run_cpp("announce", "x", "1", "2", ""))[0]["height"])

    def test_height_can_be_zero(self):
        self.assertEqual(self.discover(self.run_cpp("announce", "x", "1", "2", "0"))[0]["height"], 0.0)

    def test_tampered_announce_is_refused(self):
        app_data = bytearray(self.run_cpp("announce", "Shaolink", "38.7", "-9.1", "0"))
        app_data[-1] ^= 1
        self.assertEqual(self.discover(bytes(app_data)), [])

    def test_longest_announce_fits_in_a_packet(self):
        app_data = self.run_cpp("announce", "N" * 40, "-89.123456", "-179.123456", "1234.5")
        announce_stamp = 18
        self.assertLessEqual(19 + 64 + 10 + 10 + 64 + len(app_data) + announce_stamp, 500)

    def test_numbers(self):
        for text, want in {"38.7139": "38.7139", "38,7139": "38.7139", " -9.1334 ": "-9.1334", "+5": "5", "0": "0",
                           "-0.05": "-0.05", "90": "90", ".5": "0.5"}.items():
            self.assertEqual(self.run_cpp("number", text, -90, 90).decode(), want, text)
        for text in ["", " ", "38.7N", "nan", "inf", "0x10", "1e1", "90.1", "-91", "1.2.3", "1,2.3", "-", "4 5", "--4", "1.0000000000000001"]:
            self.assertEqual(self.run_cpp("number", text, -90, 90), b"bad", text)

    def test_names(self):
        for name in ["", "Shaolink Gateway 1", "N" * 40, "a-b_(c)"]:
            self.assertEqual(self.run_cpp("name", name), b"ok", name)
        for name in ["N" * 41, "tick`", "a>b", "a<b", "São Jorge", "a\nb"]:
            self.assertEqual(self.run_cpp("name", name), b"bad", name)

    def test_announce_timing(self):
        due = lambda *a: self.run_cpp("due", *a).decode()
        self.assertEqual(due(659, 0, 0, 1), "no")        # under 11 minutes after boot
        self.assertEqual(due(661, 0, 0, 1), "yes")
        self.assertEqual(due(5000, 1, 599, 1), "no")     # changed, but too soon
        self.assertEqual(due(5000, 1, 601, 1), "yes")
        self.assertEqual(due(50000, 1, 43199, 0), "no")  # unchanged: every 12 hours
        self.assertEqual(due(50000, 1, 43201, 0), "yes")


if __name__ == "__main__":
    unittest.main()
