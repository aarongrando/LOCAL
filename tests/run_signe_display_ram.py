#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise LOCAL's instruction RAM budget and call graph without a device."""
from pathlib import Path
import sys
import unittest
from functools import partial
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import build


class DisplayRAM(unittest.TestCase):
    def setUp(self):
        self.check = partial(build.signe_ram_check, kind="display", limits=build.SIGNE_DISPLAY_RAM)
        self.rows = [["01c01234", "l", "F", ".ram_audio", "40", name]
                     for name in build.SIGNE_DISPLAY_RAM]
        bodies = {"sa_crop_half": "call fm1_copy_forward\n goto sa_unpack_rows\n goto sa_unpack_bytes",
                  "sa_unpack_bytes": "call fm1_copy_forward",
                  "dx_halo": "call dx_glow_span"}
        self.listing = "".join(
            f"{name}:\n goto .LBB1_0\n.LBB1_0:\n {bodies.get(name, 'rts')}\n .size {name}, .-{name}\n"
            for name in build.SIGNE_DISPLAY_RAM)

    def test_target(self):
        for target, flags, enabled in (
                ("fm1", [], False),
                (None, ["-DFM1_PATTERN_PROJECT_TARGET=1"], False),
                ("fm1", ["-DFM1_PATTERN_PROJECT_TARGET=1", "-DBR_SIGNE=0"], False),
                ("fm1", ["-DFM1_PATTERN_PROJECT_TARGET=1"], True)):
            with patch.object(build, "TARGET", build.TARGETS.get(target)), patch.object(build, "CFLAGS", flags):
                self.assertEqual(bool(build.signe_device()), enabled)

    def test_placement(self):
        check = self.check
        self.assertEqual(check(self.rows, self.listing), [])
        self.assertTrue(check(self.rows[:-1], self.listing))
        self.assertTrue(check(self.rows + self.rows[:1], self.listing))
        self.rows[0][-2] = "1000"
        self.assertTrue(check(self.rows, self.listing))

    def test_calls(self):
        for entry in ("call another_helper", "callns r10", "goto another_helper", "call sa_unpack_rows"):
            listing = self.listing.replace("call dx_glow_span", entry)
            self.assertTrue(self.check(self.rows, listing), entry)
        self.assertTrue(self.check(self.rows, ""))


class VoiceRAM(unittest.TestCase):
    def test_pair(self):
        rows = [["01c06590", "l", "F", ".ram_audio", "496", "sg_render_pair"],
                ["01c06a26", "l", "F", ".ram_audio", "22e", "sg_render_under"]]
        listing = ("sg_render_pair:\n call sg_render_under\n .size sg_render_pair, .-sg_render_pair\n"
                   "sg_render_under:\n rts\n .size sg_render_under, .-sg_render_under\n")
        check = partial(build.signe_ram_check, kind="voice", limits=build.SIGNE_VOICE_RAM)
        self.assertEqual(check(rows, listing), [])
        self.assertTrue(check(rows[:1], listing))
        self.assertTrue(check(rows + rows[1:], listing))
        self.assertTrue(check(rows, listing.replace("call sg_render_under", "rts")))
        self.assertTrue(check(rows, listing.replace("rts", "call r12")))
        self.assertTrue(check(rows, listing.replace("rts", "goto sg_render_pair")))
        self.assertTrue(check(rows, listing.replace("call sg_render_under", "call sg_render_under\n call sg_render_under")))
        rows[1][-2] = "300"
        self.assertTrue(check(rows, listing))


if __name__ == "__main__":
    unittest.main()
