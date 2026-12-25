from __future__ import annotations

import re
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
INSTALLER = REPO / "installer"
SCRIPT = (INSTALLER / "ContractsEnhanced.iss").read_text(encoding="utf-8-sig")
LANGUAGES = re.findall(r'^Name: "(\w+)"; MessagesFile:', SCRIPT, re.MULTILINE)


def texts(language: str) -> dict[str, str]:
    """The messages of one language file, without the language prefix."""
    lines = (INSTALLER / "lang" / f"{language}.iss").read_text(encoding="utf-8-sig").splitlines()
    return dict(re.fullmatch(rf"{language}\.(\w+)=(.+)", line).groups()
                for line in lines if line and line[0] not in ";[")


class InstallerTests(unittest.TestCase):
    def test_sets_every_fix_of_the_configuration(self):
        ini = (REPO / "contracts-enhanced.ini").read_text(encoding="utf-8")
        fixes = set(re.findall(r"^\[(\w+)\]\n(?:;.*\n)*Enabled=", ini, re.MULTILINE)) - {"capture"}
        visual = re.search(r"^  VisualFixes = '([\w,]+)';$", SCRIPT, re.MULTILINE)
        self.assertIsNotNone(visual, "the script lists no visual fixes")
        offered = re.findall(r"^    SetFix\('(\w+)'\);$", SCRIPT, re.MULTILINE) + visual.group(1).split(",")
        self.assertCountEqual(offered, fixes)

    def test_languages_have_the_same_texts(self):
        self.assertEqual(len(LANGUAGES), 14)
        used = set(re.findall(r"\{cm:(\w+)\}", SCRIPT)) | set(re.findall(r"CustomMessage\('(\w+)'\)", SCRIPT))
        self.assertLessEqual(used, set(texts("en")))
        for language in LANGUAGES:
            with self.subTest(language=language):
                self.assertEqual(set(texts(language)), set(texts("en")))
                info = (INSTALLER / f"info-{language}.txt").read_text(encoding="utf-8-sig")
                self.assertEqual(info.count("\n* "), 9)  # five options, four facts about how it works


if __name__ == "__main__":
    unittest.main()
