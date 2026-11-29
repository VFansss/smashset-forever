#!/usr/bin/env python3
"""Unit tests for the root pure-stdlib build orchestrator (build.py)."""

from __future__ import annotations

import pathlib
import sys
import tempfile
import unittest
from unittest import mock
import zipfile

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
if str(REPO_ROOT) not in sys.path:
    sys.path.insert(0, str(REPO_ROOT))

import build as build_tool  # noqa: E402

REPO_ROOT_FOR_TESTS = pathlib.Path(build_tool.__file__).resolve().parent


class ReleaseTagTests(unittest.TestCase):
    def test_tag_must_match_project_version(self) -> None:
        info = build_tool.load_project_info()
        v = info.version
        self.assertEqual(build_tool.check_release_tag(f"v{v}", info), (v, None))
        self.assertEqual(build_tool.check_release_tag(f"refs/tags/v{v}", info), (v, None))
        self.assertEqual(build_tool.check_release_tag(f"v{v}-rc.1", info), (v, "rc.1"))
        for bad in (v, "v999.0.0", "v999.0.0-rc.1", f"v{v}-", f"v{v}-rc..1", "vfoo", "release-1"):
            with self.assertRaises(build_tool.BuildToolError, msg=bad):
                build_tool.check_release_tag(bad, info)


class BuildProfileTests(unittest.TestCase):
    def test_repository_profiles_parse(self) -> None:
        profiles = build_tool.load_build_profiles()
        for required in ("dev", "ci-test", "ci-web", "release"):
            self.assertIn(required, profiles)
        _, web_steps = profiles["ci-web"]
        self.assertEqual(
            [(s.target, s.config, s.single_file) for s in web_steps], [("wasm", "release", False)]
        )

    def test_invalid_profiles_rejected(self) -> None:
        bad_cases = [
            '{"profiles": {}}',
            '{"profiles": {"x": {"steps": [{"target": "amiga"}]}}}',
            '{"profiles": {"x": {"steps": [{"target": "win", "single_file": true}]}}}',
            '{"profiles": {"x": {"steps": [{"target": "win", "typo": true}]}}}',
        ]
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp) / "profiles.json"
            for text in bad_cases:
                path.write_text(text, encoding="utf-8")
                with self.assertRaises(build_tool.BuildToolError, msg=text):
                    build_tool.load_build_profiles(path)


class WindowsExeDependencyTests(unittest.TestCase):
    def test_built_exe_is_self_contained_when_present(self) -> None:
        exe = REPO_ROOT_FOR_TESTS / "build" / "win-mingw-release" / "smashset.exe"
        if not exe.is_file():
            self.skipTest("no local Windows release build")
        names = [n.lower() for n in build_tool.windows_exe_imported_dlls(exe)]
        self.assertIn("kernel32.dll", names)
        build_tool.check_windows_exe_is_self_contained(exe)


class ReleaseNotesTests(unittest.TestCase):
    def test_direct_commits_grouped_by_conventional_type(self) -> None:
        text = build_tool.render_direct_commit_notes(
            [
                ("aaa1111", "feat(web): add touch controls"),
                ("bbb2222", "fix: link runtime statically"),
                ("ccc3333", "docs: tweak README"),
                ("ddd4444", "random message"),
            ]
        )
        self.assertIn("## Direct commits on master", text)
        self.assertIn("### Features\n\n- **web:** add touch controls (aaa1111)", text)
        self.assertIn("### Fixes\n\n- link runtime statically (bbb2222)", text)
        self.assertIn("### Other\n\n- docs: tweak README (ccc3333)\n- random message (ddd4444)", text)
        self.assertEqual(build_tool.render_direct_commit_notes([]), "")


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

    def test_resolve_configs_supports_debug_release_and_both(self) -> None:
        self.assertEqual(build_tool.resolve_configs("debug"), ["debug"])
        self.assertEqual(build_tool.resolve_configs("release"), ["release"])
        self.assertEqual(build_tool.resolve_configs("both"), ["debug", "release"])
        with self.assertRaises(build_tool.BuildToolError):
            build_tool.resolve_configs("invalid")

    def test_typed_links_filtering_and_multiple_donations(self) -> None:
        info = build_tool.load_project_info()
        downloads = info.links_by_type("download")
        donations = info.links_by_type("donation")
        repos = info.links_by_type("repository")
        self.assertGreaterEqual(len(downloads), 1)
        self.assertGreaterEqual(len(donations), 1)
        self.assertEqual(len(repos), 1)
        self.assertTrue(all(link.type == "download" for link in downloads))
        self.assertTrue(all(link.type == "donation" for link in donations))

        multi = build_tool.ProjectInfo(
            name=info.name,
            slug=info.slug,
            version=info.version,
            license=info.license,
            description=info.description,
            original_game=info.original_game,
            links=(
                *info.links,
                build_tool.ProjectLink(
                    id="donate-extra",
                    type="donation",
                    name="Extra Tip",
                    url="https://example.org/tip",
                    note="Second donation option",
                ),
            ),
            monorepo_paths=info.monorepo_paths,
            raw=info.raw,
        )
        self.assertGreaterEqual(len(multi.links_by_type("donation")), 2)

    def test_sync_markdown_markers_downloads_and_all_links(self) -> None:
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
                "# Downloads\n"
                "<!-- BEGIN:AUTO_DOWNLOAD_LINKS -->\nold\n<!-- END:AUTO_DOWNLOAD_LINKS -->\n"
                "# All\n"
                "<!-- BEGIN:AUTO_PROJECT_LINKS -->\nold\n<!-- END:AUTO_PROJECT_LINKS -->\n",
                encoding="utf-8",
            )

            drifted = build_tool.sync_markdown_files(info, root=root, check_only=True)
            self.assertEqual(len(drifted), 2)

            changed = build_tool.sync_markdown_files(info, root=root, check_only=False)
            self.assertEqual(len(changed), 2)
            self.assertIn(info.version, readme.read_text(encoding="utf-8"))

            assets_text = assets_doc.read_text(encoding="utf-8")
            dl_section = assets_text.split("<!-- BEGIN:AUTO_DOWNLOAD_LINKS -->")[1].split(
                "<!-- END:AUTO_DOWNLOAD_LINKS -->"
            )[0]
            for dl in info.links_by_type("download"):
                self.assertIn(dl.url, dl_section)
            for don in info.links_by_type("donation"):
                self.assertNotIn(don.url, dl_section)
                self.assertIn(don.url, assets_text)

            drifted_after = build_tool.sync_markdown_files(info, root=root, check_only=True)
            self.assertEqual(drifted_after, [])

    def test_interactive_menu_dispatches_expected_cli_commands(self) -> None:
        answers = iter(
            [
                "1",       # Action 1: Build
                "custom",  # Profile prompt -> manual flow
                "win",     # Target
                "both",    # Config
                "y",       # Run CTest
                "n",       # Smoke
                "n",       # Package
                "7",       # Action 7: Show Project Info & Links
                "download",
                "n",       # JSON? No
                "0",       # Exit
            ]
        )
        dispatched: list[list[str]] = []
        outputs: list[str] = []

        def fake_dispatch(cli_args: list[str]) -> int:
            dispatched.append(cli_args)
            return 0

        rc = build_tool.run_interactive_menu(
            input_fn=lambda _prompt: next(answers),
            output_fn=outputs.append,
            dispatch_fn=fake_dispatch,
        )
        self.assertEqual(rc, 0)
        self.assertEqual(
            dispatched,
            [
                ["build", "-t", "win", "-c", "both", "--test"],
                ["info", "--link-type", "download"],
            ],
        )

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
            (root / "docs" / "THIRD_PARTY_LICENSES.md").write_text("# Third Party\n", encoding="utf-8")
            (root / "docs" / "THIRD_PARTY_LICENSES.md").write_text("# Third Party\n", encoding="utf-8")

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
            self.assertEqual(
                names,
                ["ASSETS.md", "LICENSE", "README.md", "THIRD_PARTY_LICENSES.md", "smashset.exe"],
            )

    def test_sync_web_project_info_and_wasm_staging_modes(self) -> None:
        info = build_tool.load_project_info()
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            (root / "docs").mkdir(parents=True)
            (root / "web").mkdir(parents=True)
            (root / "README.md").write_text("# Readme\n", encoding="utf-8")
            (root / "LICENSE").write_text("AGPL-3.0\n", encoding="utf-8")
            (root / "docs" / "ASSETS.md").write_text("# Assets\n", encoding="utf-8")
            (root / "docs" / "THIRD_PARTY_LICENSES.md").write_text("# Third Party\n", encoding="utf-8")
            (root / "web" / "index.html").write_text(
                '<!DOCTYPE html><html><head><link rel="stylesheet" href="./style.css" /></head>'
                '<body><script src="./smashset.js"></script>'
                '<script src="./app.js"></script></body></html>\n',
                encoding="utf-8",
            )
            (root / "web" / "style.css").write_text("body { margin: 0; }\n", encoding="utf-8")
            (root / "web" / "app.js").write_text("console.log('app');\n", encoding="utf-8")

            drifted = build_tool.sync_markdown_files(info, root=root, check_only=True)
            self.assertEqual(drifted, [root / "web" / "project_info.json"])
            changed = build_tool.sync_markdown_files(info, root=root, check_only=False)
            self.assertEqual(changed, [root / "web" / "project_info.json"])
            self.assertEqual(build_tool.sync_markdown_files(info, root=root, check_only=True), [])

            cmake_dir = root / "build" / "wasm-release"
            cmake_dir.mkdir(parents=True)
            (cmake_dir / "smashset.js").write_text(
                "var marker = '</script>';\nfunction createSmashSetModule() {}",
                encoding="utf-8",
            )
            (cmake_dir / "smashset.wasm").write_bytes(b"\x00asm\x01\x00\x00\x00")

            std_site = build_tool.stage_wasm_site(
                info=info,
                cmake_dir=cmake_dir,
                site_dir=cmake_dir / "site",
                root=root,
                single_file=False,
            )
            self.assertEqual(
                sorted(p.name for p in std_site.iterdir()),
                ["app.js", "index.html", "project_info.json", "smashset.js", "smashset.wasm", "style.css"],
            )

            sf_cmake = root / "build" / "wasm-release-singlefile"
            sf_cmake.mkdir(parents=True)
            (sf_cmake / "smashset.js").write_text(
                "var marker = '</script>';\nfunction createSmashSetModule() {}",
                encoding="utf-8",
            )
            sf_site = build_tool.stage_wasm_site(
                info=info,
                cmake_dir=sf_cmake,
                site_dir=sf_cmake / "site",
                root=root,
                single_file=True,
            )
            html = (sf_site / "index.html").read_text(encoding="utf-8")
            self.assertNotIn('<script src="./smashset.js">', html)
            self.assertNotIn('<link rel="stylesheet"', html)
            self.assertIn("window.SMASHSET_PROJECT_INFO =", html)
            self.assertIn("<\\/script>", html)
            self.assertEqual(sorted(p.name for p in sf_site.iterdir()), ["index.html"])

            pkg_zip = build_tool.package_public_release(
                info=info,
                target="wasm",
                config="release",
                binary_dir=sf_cmake,
                root=root,
                single_file=True,
            )
            with zipfile.ZipFile(pkg_zip, "r") as zf:
                self.assertEqual(
                    sorted(zf.namelist()),
                    ["ASSETS.md", "LICENSE", "README.md", "THIRD_PARTY_LICENSES.md", "index.html"],
                )

    def test_interactive_menu_wasm_single_file_and_serve(self) -> None:
        answers = iter(
            [
                "1",       # Build
                "custom",  # Profile prompt -> manual flow
                "wasm",    # Target
                "release", # Config
                "y",       # Single-file
                "n",       # Tests
                "n",       # Smoke
                "n",       # Package
                "8",       # Serve
                "release", # Config
                "8080",    # Port
                "n",       # Private?
                "y",       # Single-file?
                "0",       # Exit
            ]
        )
        dispatched: list[list[str]] = []

        with tempfile.TemporaryDirectory() as tmp:
            site = pathlib.Path(tmp)
            (site / "index.html").write_text("<html></html>", encoding="utf-8")
            with mock.patch.object(build_tool, "resolve_wasm_site_dir", return_value=site):
                rc = build_tool.run_interactive_menu(
                    input_fn=lambda _prompt: next(answers),
                    output_fn=lambda _msg: None,
                    dispatch_fn=lambda cli: (dispatched.append(cli), 0)[1],
                )
        self.assertEqual(rc, 0)
        self.assertEqual(
            dispatched,
            [
                ["build", "-t", "wasm", "-c", "release", "--single-file"],
                ["serve", "-c", "release", "--port", "8080", "--single-file"],
            ],
        )

    def test_interactive_serve_builds_only_when_site_is_missing(self) -> None:
        answers = iter(["8", "release", "8080", "n", "n", "y", "0"])
        dispatched: list[list[str]] = []
        with tempfile.TemporaryDirectory() as tmp:
            missing = pathlib.Path(tmp) / "site"
            with mock.patch.object(build_tool, "resolve_wasm_site_dir", return_value=missing):
                rc = build_tool.run_interactive_menu(
                    input_fn=lambda _prompt: next(answers),
                    output_fn=lambda _msg: None,
                    dispatch_fn=lambda cli: (dispatched.append(cli), 0)[1],
                )
        self.assertEqual(rc, 0)
        self.assertEqual(
            dispatched,
            [["build", "-t", "wasm", "-c", "release"], ["serve", "-c", "release", "--port", "8080"]],
        )

    def test_single_file_flag_rejected_for_non_wasm_target(self) -> None:
        info = build_tool.load_project_info()
        with self.assertRaises(build_tool.BuildToolError):
            build_tool.build_single_target(
                info=info,
                target="win",
                config="release",
                run_tests=False,
                run_smoke=False,
                do_package=False,
                private_bundle=None,
                single_file=True,
            )
        self.assertEqual(build_tool.main(["build", "-t", "win", "-c", "release", "--single-file"]), 1)



class AndroidBuildToolTests(unittest.TestCase):
    def _make_apk(self, path: pathlib.Path, extra: dict[str, bytes] | None = None) -> None:
        path.parent.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(path, "w") as zf:
            zf.writestr("AndroidManifest.xml", b"<manifest/>")
            zf.writestr("classes.dex", b"dex")
            for abi in build_tool.parse_android_abis(None):
                zf.writestr(f"lib/{abi}/libmain.so", b"ELF")
            zf.writestr("assets/project_info.json", b"{}")
            for name, data in (extra or {}).items():
                zf.writestr(name, data)

    def test_jdk_feature_version_reads_release_file(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            jdk = pathlib.Path(tmp)
            self.assertIsNone(build_tool.jdk_feature_version(jdk))
            (jdk / "release").write_text(
                'IMPLEMENTOR="Microsoft"\nJAVA_VERSION="21.0.13"\n', encoding="utf-8"
            )
            self.assertEqual(build_tool.jdk_feature_version(jdk), 21)

    def test_android_apk_output_prefers_signed_release(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            out = root / "android" / "app" / "build" / "outputs" / "apk" / "release"
            out.mkdir(parents=True)
            (out / "app-release-unsigned.apk").write_bytes(b"x")
            self.assertEqual(build_tool.android_apk_output("release", root).name, "app-release-unsigned.apk")
            (out / "app-release.apk").write_bytes(b"x")
            self.assertEqual(build_tool.android_apk_output("release", root).name, "app-release.apk")
            self.assertEqual(build_tool.android_apk_output("debug", root).name, "app-debug.apk")

    def test_android_apk_names_say_where_they_run(self) -> None:
        self.assertEqual(build_tool.android_apk_name(None), "SmashSetForever-universal.apk")
        self.assertEqual(
            build_tool.android_apk_name("x86_64, armeabi-v7a,arm64-v8a"), "SmashSetForever-universal.apk"
        )
        self.assertEqual(build_tool.android_apk_name("arm64-v8a"), "SmashSetForever-arm64-v8a.apk")
        self.assertEqual(build_tool.android_apk_name("x86_64"), "SmashSetForever-x86_64.apk")

    def test_android_packaging_requires_a_universal_apk(self) -> None:
        info = build_tool.load_project_info()
        signing = {name: "x" for name in build_tool.ANDROID_SIGNING_ENV}
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            bin_dir = root / "build" / "android-release"
            apk = bin_dir / "SmashSetForever-universal.apk"
            bin_dir.mkdir(parents=True)
            with zipfile.ZipFile(apk, "w") as zf:
                zf.writestr("lib/arm64-v8a/libmain.so", b"ELF")
            self.assertEqual(build_tool.apk_abis(apk), {"arm64-v8a"})
            with mock.patch.dict("os.environ", signing, clear=True):
                with self.assertRaises(build_tool.BuildToolError):
                    build_tool.package_public_release(info, "android", "release", bin_dir, root=root)

    def test_android_packaging_is_asset_free_and_signed(self) -> None:
        info = build_tool.load_project_info()
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            bin_dir = root / "build" / "android-release"
            apk = bin_dir / "SmashSetForever-universal.apk"
            self._make_apk(apk)

            with mock.patch.dict("os.environ", {}, clear=True):
                with self.assertRaises(build_tool.BuildToolError):
                    build_tool.package_public_release(info, "android", "release", bin_dir, root=root)

            signing = {name: "x" for name in build_tool.ANDROID_SIGNING_ENV}
            with mock.patch.dict("os.environ", signing, clear=True):
                out = build_tool.package_public_release(info, "android", "release", bin_dir, root=root)
            self.assertEqual(out.name, f"{info.slug}-{info.version}-android-universal-release.apk")
            self.assertTrue(out.is_file())

            for bad in ("assets/Data/BMP/Palette", "assets/SmashSet.zip", "assets/Title.mid"):
                self._make_apk(apk, {bad: b"orig"})
                with mock.patch.dict("os.environ", signing, clear=True):
                    with self.assertRaises(build_tool.BuildToolError, msg=bad):
                        build_tool.package_public_release(info, "android", "release", bin_dir, root=root)


if __name__ == "__main__":
    unittest.main()
