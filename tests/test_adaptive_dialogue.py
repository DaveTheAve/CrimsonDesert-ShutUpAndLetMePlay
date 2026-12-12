"""Exercise adaptive dialogue resolution and record reads without game files."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent


class AdaptiveDialogue(unittest.TestCase):
    def test_native_contracts_and_bounded_record_reader(self):
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / 'adaptive_dialogue_harness'
            subprocess.run(
                ['g++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
                 '-Wno-misleading-indentation',
                 str(ROOT / 'tests/adaptive_dialogue_harness.cpp'), '-o', str(binary)],
                check=True, capture_output=True, timeout=60)
            result = subprocess.run([str(binary)], check=True, capture_output=True,
                                    text=True, timeout=60)
            self.assertIn('adaptive dialogue contract assertions', result.stdout)


if __name__ == '__main__':
    unittest.main()
