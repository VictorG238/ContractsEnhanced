from __future__ import annotations

import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "tools"))

import package_release  # noqa: E402
from pe_builder import build_pe  # noqa: E402


class PackageTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.repo = Path(temp.name)
        self.out = self.repo / "dist"
        self.dll = self.repo / "d3d8.dll"
        (self.repo / "src").mkdir()
        (self.repo / "docs").mkdir()
        (self.repo / "src" / "version.h").write_text('#define CONTRACTS_ENHANCED_VERSION "0.1.0"\n')
        (self.repo / "docs" / "INSTALL.md").write_bytes(b"# Install\n")
        (self.repo / "contracts-enhanced.ini").write_bytes(b"[framelimit]\r\nEnabled=0\r\n")
        (self.repo / "CHANGELOG.md").write_bytes(b"## 0.1.0\n")
        (self.repo / "LICENSE").write_bytes(b"MIT License\n")
        (self.repo / "unexpected-game-file.exe").write_bytes(b"must stay outside the zip")

    def write_proxy(self, *, version="0.1.0", pe32plus=False, exports=("Direct3DCreate8",)):
        identifier = f"Contracts Enhanced {version}\0".encode("ascii")
        data = build_pe(pe32plus=pe32plus, exports=exports, overlay=identifier).data
        self.dll.write_bytes(data)
        return data

    def test_packages_only_release_inputs(self):
        data = self.write_proxy()
        archive_path = package_release.build(self.dll, self.out, self.repo)
        self.assertEqual(archive_path.name, "ContractsEnhanced-0.1.0.zip")
        with zipfile.ZipFile(archive_path) as archive:
            self.assertEqual(set(archive.namelist()),
                             {"d3d8.dll", "contracts-enhanced.ini", "INSTALL.md", "CHANGELOG.md", "LICENSE"})
            self.assertIsNone(archive.testzip())
            self.assertEqual(archive.read("d3d8.dll"), data)
            self.assertEqual(archive.read("contracts-enhanced.ini"), b"[framelimit]\r\nEnabled=0\r\n")

    def test_checks_version_architecture_and_export(self):
        for options, message in [
            ({"version": "0.1.01"}, "build identifier"),
            ({"pe32plus": True}, "Win32 Direct3D 8 proxy"),
            ({"exports": ("OtherExport",)}, "Win32 Direct3D 8 proxy"),
        ]:
            with self.subTest(options=options):
                self.write_proxy(**options)
                with self.assertRaisesRegex(ValueError, message):
                    package_release.build(self.dll, self.out, self.repo)
                self.assertFalse(self.out.exists())

    def test_release_notes_take_only_the_version_section(self):
        (self.repo / "CHANGELOG.md").write_text(
            "# Changelog\n\n## 0.2.0\n\n- Newer.\n\n## 0.1.0\n\n- Fixed the clock: 67.4°.\n\n## 0.0.9\n\n- Older.\n",
            encoding="utf-8")
        notes = package_release.release_notes("0.1.0", self.repo)
        self.assertTrue(notes.startswith("- Fixed the clock: 67.4°.\n"))
        self.assertNotIn("Newer", notes)
        self.assertNotIn("Older", notes)
        self.assertIn("ContractsEnhanced-Setup-0.1.0.exe", notes)
        with self.assertRaisesRegex(ValueError, "heading"):
            package_release.release_notes("0.1.01", self.repo)

    def test_checks_changelog_for_exact_version(self):
        self.write_proxy()
        (self.repo / "CHANGELOG.md").write_bytes(b"## 0.1.01\n")
        with self.assertRaisesRegex(ValueError, "heading"):
            package_release.build(self.dll, self.out, self.repo)
