"""Read-only runtime and sampling tests using a synthetic process and data."""
from __future__ import annotations

import ctypes
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "tools"))

import runtime_dump  # noqa: E402
import watch_values  # noqa: E402


class WatchChainTests(unittest.TestCase):
    def test_parse_and_follow(self):
        memory = {0x1000: 0x2000, 0x2020: 1920, 0x2024: 1080}
        name, base, offsets = watch_values.parse_chain("height=0x1000>+0x24")
        self.assertEqual((name, base, offsets), ("height", 0x1000, [0x24]))
        self.assertEqual(watch_values.read_chain(memory.get, base, offsets), 1080)
        self.assertIsNone(watch_values.read_chain({}.get, base, offsets))
        self.assertEqual(watch_values.parse_chain("origin=0x1000>+0x4>-0x8")[2], [4, -8])
        with self.assertRaises(ValueError):
            watch_values.parse_chain("bad")

    def test_format_values(self):
        self.assertEqual(watch_values.show("delta:f", 0x3C888889), "0.01666667")
        self.assertEqual(watch_values.show("clock", 0xFFFFFFFF), "-1")
        self.assertEqual(watch_values.show("clock", None), "None")

    def test_summarize_at_explicit_clock_scale(self):
        lines = ["[0 ms] clock=100 dt:f=0.01666667", "[1000 ms] clock=350 dt:f=0.01666667",
                 "[2000 ms] clock=600 dt:f=0.01666667", "[3000 ms] clock=1 dt:f=0.01666667",
                 "[4000 ms] clock=1 dt:f=0.01666667", "[5000 ms] clock=1 dt:f=0.01666667"]
        first, reset, paused = watch_values.summarize(lines, ticks_per_second=250, window_s=2.0)
        self.assertEqual(first["clock_rate"], 1.0)
        self.assertEqual(first["fps_from_dt"], 60.0)
        self.assertIsNone(reset["clock_rate"])
        self.assertTrue(paused["paused"])


class CaptureGuardTests(unittest.TestCase):
    def test_unknown_image_refused_before_output(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            image = root / runtime_dump.IMAGE_NAME
            image.write_bytes(b"unknown executable")
            out = root / "dump"
            with patch.object(runtime_dump, "find_pids", return_value=[1]), patch.object(
                    runtime_dump, "Process") as process:
                process.return_value.image_path.return_value = str(image)
                with self.assertRaisesRegex(SystemExit, "unknown executable hash"):
                    runtime_dump.attach_capture(out, wait=0)
                process.return_value.close.assert_called_once()
            self.assertFalse(out.exists())


@unittest.skipUnless(sys.platform == "win32" and ctypes.sizeof(ctypes.c_void_p) == 8,
                     "64-bit Windows only")
class RuntimeReadTests(unittest.TestCase):
    def test_reads_own_process_without_write_access(self):
        data = bytes(range(256)) * 32
        buffer = ctypes.create_string_buffer(data, len(data))
        process = runtime_dump.Process(os.getpid())
        self.addCleanup(process.close)
        address = ctypes.addressof(buffer)
        self.assertEqual(process.read(address, len(data)), data)
        self.assertEqual(process.dump_range(address, len(data))[0], data)
        self.assertEqual(Path(process.image_path()), Path(sys.executable))
        self.assertIn(os.getpid(), runtime_dump.find_pids(Path(sys.executable).name))
