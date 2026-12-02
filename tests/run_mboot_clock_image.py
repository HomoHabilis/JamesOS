#!/usr/bin/env python3
"""Exercise the final target image checks using pi32v2 objdump syntax."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from build import check_mboot_clock_image


class ClockImageTest(unittest.TestCase):
    symbols = """01c08000 l F .data 00000006 fm1_mboot_clock_switch_ram
01c08000 .data 00000000 _data_start
02000130 *ABS* 00000000 _data_load
01c08000 .data 00000000 _mboot_clock_start
01c08008 .data 00000000 _mboot_clock_end
01c08010 .data 00000000 _data_end"""
    listing = ("1c08000: 20 00  \tcsync\n"
               "1c08002: f7 9f  \tgoto -2 <fm1_mboot_clock_switch_ram+0x2 : 1c08002 >\n"
               "1c08004: 80 00  \trts")
    image = bytes(16) + bytes.fromhex("20 00 f7 9f 80 00 00 00")

    def test_complete_leaf(self):
        check_mboot_clock_image(self.symbols, self.listing, self.image)

    def test_invalid(self):
        for description, symbols, listing, image in (
            ("placement", self.symbols.replace("F .data", "F .text"), self.listing, self.image),
            ("prefix", self.symbols.replace("01c08000 .data 00000000 _data_start",
                                             "01c08004 .data 00000000 _data_start"), self.listing, self.image),
            ("symbol", self.symbols.replace("_data_load", "unrelated"), self.listing, self.image),
            ("gap", self.symbols, self.listing.split("\n", 1)[1], self.image),
            ("call", self.symbols, self.listing.replace("csync", "callns r0"), self.image),
            ("unknown", self.symbols, self.listing.replace("csync", "<unknown instruction>"), self.image),
            ("external branch", self.symbols, self.listing.replace(": 1c08002 >", ": 1c08008 >"), self.image),
            ("mid-instruction", self.symbols, self.listing.replace(": 1c08002 >", ": 1c08001 >"), self.image),
            ("indirect branch", self.symbols, self.listing.replace("goto -2", "goto r0"), self.image),
            ("flash reference", self.symbols, self.listing.replace("csync", "r2 = 33554720 <_start : 2000120 >"), self.image),
            ("package change", self.symbols, self.listing, self.image[:16] + bytes(8)),
            ("missing padding", self.symbols, self.listing, self.image[:-1]),
        ):
            with self.subTest(description), self.assertRaises(ValueError):
                check_mboot_clock_image(symbols, listing, image)


if __name__ == "__main__":
    unittest.main()
