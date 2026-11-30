"""Prevent partial relocation masks and accidental wildcard expansion."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent/'tools'))
from check_signature_masks import relocation_mask, audit


class SignatureMasks(unittest.TestCase):
    def test_all_reviewed_modern_signatures(self):
        self.assertEqual(audit(), 26)

    def test_vex_rip_load_masks_all_four_bytes(self):
        # vmovss xmm0,[rip+0x05040302]; ret
        code = bytes.fromhex('c5 fa 10 05 02 03 04 05 c3')
        self.assertEqual(relocation_mask(code), bytes.fromhex('ff ff ff ff 00 00 00 00 ff'))

    def test_rip_displacement_is_not_trailing_immediate(self):
        # mov dword ptr [rip+0x12345678],0x44332211; ret
        code = bytes.fromhex('c7 05 78 56 34 12 11 22 33 44 c3')
        self.assertEqual(relocation_mask(code), bytes.fromhex('ff ff 00 00 00 00 ff ff ff ff ff'))

    def test_external_calls_only(self):
        # call external; call internal ret; jmp internal ret; ret
        code = bytes.fromhex('e8 00 10 00 00 e8 05 00 00 00 e9 00 00 00 00 c3')
        self.assertEqual(relocation_mask(code), b'\xff'+bytes(4)+b'\xff'*11)

    def test_object_fields_and_short_branches_stay_exact(self):
        code = bytes.fromhex('48 8b 81 e8 01 00 00 75 00 c3')
        self.assertEqual(relocation_mask(code), b'\xff'*len(code))
