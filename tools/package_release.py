#!/usr/bin/env python3
"""Package the Win32 proxy, its default configuration and player documentation."""
from __future__ import annotations

import argparse
import hashlib
import re
import subprocess
import sys
import zipfile
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO / "tools"))
import pe_inspect  # noqa: E402


def read_version(repo: Path = REPO) -> str:
    text = (repo / "src" / "version.h").read_text(encoding="utf-8")
    match = re.search(r'^#define CONTRACTS_ENHANCED_VERSION "(\d+\.\d+\.\d+)"$', text, re.MULTILINE)
    if not match:
        raise ValueError("src/version.h has no CONTRACTS_ENHANCED_VERSION")
    return match.group(1)


def release_notes(version: str, repo: Path = REPO) -> str:
    """The CHANGELOG.md section of `version` (without its heading), followed by the install instructions."""
    lines = (repo / "CHANGELOG.md").read_text(encoding="utf-8").splitlines()
    start = next((i for i, line in enumerate(lines) if line.split()[:2] == ["##", version]), None)
    if start is None:
        raise ValueError(f"CHANGELOG.md has no heading for {version}")
    end = next((i for i in range(start + 1, len(lines)) if lines[i].startswith("## ")), len(lines))
    body = "\n".join(lines[start + 1:end]).strip()
    return (f"{body}\n\n## Install\n\n"
            f"Run `ContractsEnhanced-Setup-{version}.exe` and follow the wizard, or unpack "
            f"`ContractsEnhanced-{version}.zip` next to `HitmanContracts.exe` (see INSTALL.md inside). "
            "Supported: Hitman: Contracts, Steam version 1.0.0.175.\n")


def build(dll: Path, out_dir: Path, repo: Path = REPO) -> Path:
    version = read_version(repo)
    data = dll.read_bytes()
    identifier = re.escape(f"Contracts Enhanced {version}".encode("ascii"))
    if not re.search(identifier + rb"(?![0-9])", data):
        raise ValueError(f"{dll} does not contain the Contracts Enhanced {version} build identifier")
    report = pe_inspect.inspect_bytes(data)
    coff = report["coff"]
    exports = (report["exports"] or {}).get("functions", [])
    if (report["format"] != "PE32" or coff["machine"] != "i386" or "DLL" not in coff["flags"]
            or not any("Direct3DCreate8" in entry["names"] and "forwarder" not in entry for entry in exports)):
        raise ValueError(f"{dll} is not a Win32 Direct3D 8 proxy")

    changelog = (repo / "CHANGELOG.md").read_text(encoding="utf-8")
    if not any(line.split()[:2] == ["##", version] for line in changelog.splitlines()):
        raise ValueError(f"CHANGELOG.md has no heading for {version}")
    files = {
        "d3d8.dll": data,
        "contracts-enhanced.ini": (repo / "contracts-enhanced.ini").read_bytes(),
        "INSTALL.md": (repo / "docs" / "INSTALL.md").read_bytes(),
        "CHANGELOG.md": changelog.encode("utf-8"),
        "LICENSE": (repo / "LICENSE").read_bytes(),
    }
    out_dir.mkdir(parents=True, exist_ok=True)
    target = out_dir / f"ContractsEnhanced-{version}.zip"
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as archive:
        for name, content in files.items():
            archive.writestr(name, content)
    return target


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dll", type=Path, default=REPO / "build" / "Release" / "d3d8.dll")
    parser.add_argument("--out", type=Path, default=REPO / "dist")
    parser.add_argument("--iscc", type=Path, metavar="PATH", help="also build the installer with Inno Setup 6")
    parser.add_argument("--notes", type=Path, metavar="FILE",
                        help="only write the release notes of the current version (UTF-8) to FILE")
    args = parser.parse_args(argv)
    if args.notes is not None:
        try:
            args.notes.parent.mkdir(parents=True, exist_ok=True)
            args.notes.write_text(release_notes(read_version()), encoding="utf-8")
        except (OSError, ValueError) as exc:
            parser.exit(1, f"{exc}\n")
        return 0
    try:
        target = build(args.dll, args.out)
        if args.iscc is not None:
            subprocess.run([
                str(args.iscc.resolve()),
                f"/DAppVersion={read_version()}",
                f"/DProxyDll={args.dll.resolve()}",
                f"/O{args.out.resolve()}",
                str(REPO / "installer" / "ContractsEnhanced.iss"),
            ], check=True)
    except subprocess.CalledProcessError as exc:
        parser.exit(1, f"Inno Setup compilation failed ({exc.returncode})\n")
    except (OSError, ValueError) as exc:
        parser.exit(1, f"{exc}\n")
    print(f"wrote {target} (sha256 {hashlib.sha256(target.read_bytes()).hexdigest()})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
