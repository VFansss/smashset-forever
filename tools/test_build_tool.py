#!/usr/bin/env python3
"""Unit tests for the pure-stdlib build orchestrator (tools/build.py)."""

from __future__ import annotations

import pathlib
import sys
import tempfile
import unittest
import zipfile

TOOLS_DIR = pathlib.Path(__file__).resolve().parent
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

import build as build_tool  # noqa: E402


class BuildToolTests(unittest.TestCase):
    def test_semver_bump_and_validation(self) -> None:
        self.assertEqual(build_tool.bump_semver("0.1.0", "patch"), "0.1.1")
        self.assertEqual(build_tool.bump_semver("0.1.9", "minor"), "0.2.0")
        self.assertEqual(build_tool.bump_semver("1.4.2", "major"), "2.0.0")
        self.assertEqual(build_tool.bump_semver("0.1.0", explicit="2.3.4"), "2.3.4")
        with self.assertRaises(build_tool.BuildToolError):
            build_tool.parse_semver("0.1")
        with self.assertRaises(build_tool.BuildToolError):
            build_tool.parse_semver("01.2.3")

    def test_sync_markdown_markers_and_drift_check(self) -> None:
        info = build_tool.load_project_info()
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            (root / "docs").mkdir(parents=True)
            readme = root / "README.md"
            assets_doc = root / "docs" / "ASSETS.md"
            readme.write_text(
                "# Title\n<!-- BEGIN:AUTO_PROJECT_META -->\nold\n<!-- END:AUTO_PROJECT_META -->\n",
                encoding="utf-8",
            )
            assets_doc.write_text(
                "# Assets\n<!-- BEGIN:AUTO_PROJECT_LINKS -->\nold\n<!-- END:AUTO_PROJECT_LINKS -->\n",
                encoding="utf-8",
            )

            drifted = build_tool.sync_markdown_files(info, root=root, check_only=True)
            self.assertEqual(len(drifted), 2)

            changed = build_tool.sync_markdown_files(info, root=root, check_only=False)
            self.assertEqual(len(changed), 2)
            self.assertIn(info.version, readme.read_text(encoding="utf-8"))
            self.assertIn(info.links.original_site, assets_doc.read_text(encoding="utf-8"))

            drifted_after = build_tool.sync_markdown_files(info, root=root, check_only=True)
            self.assertEqual(drifted_after, [])

    def test_private_bundle_strips_saves_and_wrappers(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            src_zip = root / "SmashSet_v2.3.zip"
            with zipfile.ZipFile(src_zip, "w", compression=zipfile.ZIP_DEFLATED) as zf:
                zf.writestr("SmashSet_2.3/Data/BMP/Title.bmp", b"BM1234")
                zf.writestr("SmashSet_2.3/Data/WAVE/Hit1.wav", b"RIFF")
                zf.writestr("SmashSet_2.3/SmashSet.exe", b"MZ")
                zf.writestr("SmashSet_2.3/Save/GameData.sav", b"SECRET_SAVE")
                zf.writestr("SmashSet_2.3/D3D9.dll", b"WRAPPER")
                zf.writestr("SmashSet_2.3/dgVoodoo.conf", b"INI")

            out_zip = root / "sanitized.zip"
            count, has_exe = build_tool.create_sanitized_bundle_zip(src_zip, out_zip)
            self.assertEqual(count, 3)
            self.assertTrue(has_exe)

            with zipfile.ZipFile(out_zip, "r") as zf:
                names = sorted(zf.namelist())
            self.assertEqual(
                names,
                ["Data/BMP/Title.bmp", "Data/WAVE/Hit1.wav", "SmashSet.exe"],
            )

            out_cpp = root / "bundle.cpp"
            build_tool.generate_private_bundle_cpp(out_zip, out_cpp)
            cpp_text = out_cpp.read_text(encoding="utf-8")
            self.assertIn("embedded_private_bundle_bytes", cpp_text)
            self.assertIn("return true;", cpp_text)

    def test_public_packaging_remains_asset_free(self) -> None:
        info = build_tool.load_project_info()
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            (root / "docs").mkdir(parents=True)
            (root / "README.md").write_text("# Readme\n", encoding="utf-8")
            (root / "LICENSE").write_text("AGPL-3.0\n", encoding="utf-8")
            (root / "docs" / "ASSETS.md").write_text("# Assets\n", encoding="utf-8")

            bin_dir = root / "build" / "win-mingw-release"
            bin_dir.mkdir(parents=True)
            (bin_dir / "smashset.exe").write_bytes(b"FAKEBIN")
            (bin_dir / "SmashSet.exe").write_bytes(b"ORIG_SHOULD_NOT_BE_PACKAGED")
            (bin_dir / "Data").mkdir()
            (bin_dir / "Data" / "Title.bmp").write_bytes(b"BM")

            pkg_zip = build_tool.package_public_release(
                info=info,
                target="win",
                config="release",
                binary_dir=bin_dir,
                root=root,
            )
            self.assertTrue(pkg_zip.is_file())
            with zipfile.ZipFile(pkg_zip, "r") as zf:
                names = sorted(zf.namelist())
            self.assertEqual(names, ["ASSETS.md", "LICENSE", "README.md", "smashset.exe"])


if __name__ == "__main__":
    unittest.main()
