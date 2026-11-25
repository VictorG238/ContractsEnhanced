"""Verify the shared agent instructions and mirrored skill registrations."""
import re
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SKILLS = {
    "binary-analysis",
    "ghidra-analysis",
    "graphics-research",
    "research-documentation",
    "reverse-engineering",
    "runtime-debugging",
}


class SkillFiles(unittest.TestCase):
    def test_skill_trees_match(self):
        agents = ROOT / ".agents" / "skills"
        claude = ROOT / ".claude" / "skills"
        for tree in (agents, claude):
            self.assertEqual({path.parent.name for path in tree.glob("*/SKILL.md")}, SKILLS)
        for name in sorted(SKILLS):
            with self.subTest(skill=name):
                relative = Path(name) / "SKILL.md"
                self.assertEqual(
                    (agents / relative).read_text(encoding="utf-8"),
                    (claude / relative).read_text(encoding="utf-8"),
                )

    def test_skill_metadata_and_registration(self):
        guides = ROOT / ".agents" / "skills"
        sources = (ROOT / "AGENTS.md").read_text(encoding="utf-8")
        descriptions = set()
        for name in sorted(SKILLS):
            with self.subTest(skill=name):
                text = (guides / name / "SKILL.md").read_text(encoding="utf-8")
                frontmatter = re.match(r'^---\nname: ([a-z-]+)\ndescription: "([^"\n]+)"\n---\n', text)
                self.assertIsNotNone(frontmatter)
                self.assertEqual(frontmatter[1], name)
                self.assertIn("Use when", frontmatter[2])
                self.assertNotIn(frontmatter[2], descriptions)
                descriptions.add(frontmatter[2])
                self.assertIn(f".agents/skills/{name}/SKILL.md", sources)

    def test_skill_document_references(self):
        guides = ROOT / ".agents" / "skills"
        for name in sorted(SKILLS):
            text = (guides / name / "SKILL.md").read_text(encoding="utf-8")
            for reference in sorted(set(re.findall(r"docs/[A-Z_]+\.md", text))):
                with self.subTest(skill=name, document=reference):
                    self.assertTrue((ROOT / reference).is_file())

    def test_claude_imports_shared_instructions(self):
        self.assertIn("@AGENTS.md", (ROOT / "CLAUDE.md").read_text(encoding="utf-8").splitlines())
