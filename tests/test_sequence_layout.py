"""Exercise native-only sequence field movement without a game executable."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent


class SequenceLayout(unittest.TestCase):
    def test_native_settings_contract_and_required_route_guards(self):
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / 'sequence_contract_harness'
            subprocess.run(
                ['g++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
                 '-Wno-misleading-indentation',
                 str(ROOT / 'tests/sequence_contract_harness.cpp'), '-o', str(binary)],
                check=True, capture_output=True, timeout=60)
            result = subprocess.run([str(binary)], check=True, capture_output=True,
                                    text=True, timeout=60)
            self.assertIn('aligned native settings shifts accepted, unrelated changes rejected', result.stdout)


if __name__ == '__main__':
    unittest.main()
