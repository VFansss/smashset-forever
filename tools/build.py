#!/usr/bin/env python3
"""Pure Python stdlib monorepo build orchestrator and metadata sync CLI for SmashSet Forever.

Zero external dependencies: uses only Python 3 standard library modules (argparse, dataclasses,
json, pathlib, re, shutil, subprocess, sys, zipfile).
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass
import json
import os
import pathlib
import platform
import re
import shutil
import struct
import subprocess
import sys
import zipfile


REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
PROJECT_INFO_PATH = REPO_ROOT / "config" / "project_info.json"

AUTO_META_BEGIN = "<!-- BEGIN:AUTO_PROJECT_META -->"
AUTO_META_END = "<!-- END:AUTO_PROJECT_META -->"
AUTO_LINKS_BEGIN = "<!-- BEGIN:AUTO_PROJECT_LINKS -->"
AUTO_LINKS_END = "<!-- END:AUTO_PROJECT_LINKS -->"

PRIVATE_BUILD_BANNER = "PRIVATE BUILD — DO NOT REDISTRIBUTE"

FORBIDDEN_PUBLIC_PACKAGE_NAMES = {
    "smashset.exe",
    "d3d9.dll",
    "dgvoodoo.conf",
    "palette",
}
FORBIDDEN_PUBLIC_PACKAGE_EXTS = {
    ".sav",
    ".mid",
    ".wav",
    ".bmp",
    ".sf2",
    ".exe",  # Only smashset.exe (explicitly whitelisted) is allowed in Win package.
}


class BuildToolError(RuntimeError):
    """Expected operational or validation failure in build orchestrator commands."""


@dataclass(frozen=True)
class OriginalGameInfo:
    title: str
    developer: str
    version: str
    years: str
    executable: str
    license_summary: str


@dataclass(frozen=True)
class ProjectLinks:
    repository: str
    original_site: str
    original_archive: str
    donations: str


@dataclass(frozen=True)
class AssetMirror:
    name: str
    url: str
    note: str


@dataclass(frozen=True)
class ProjectInfo:
    name: str
    slug: str
    version: str
    license: str
    description: str
    original_game: OriginalGameInfo
    links: ProjectLinks
    asset_mirrors: tuple[AssetMirror, ...]
    monorepo_paths: dict[str, str]
    raw: dict


@dataclass(frozen=True)
class TargetSpec:
    name: str
    debug_preset: str
    release_preset: str
    binary_name: str
    implemented: bool = True
    pending_note: str = ""


TARGET_SPECS: dict[str, TargetSpec] = {
    "win": TargetSpec(
        name="win",
        debug_preset="win-mingw-debug",
        release_preset="win-mingw-release",
        binary_name="smashset.exe",
    ),
    "linux": TargetSpec(
        name="linux",
        debug_preset="default-debug",
        release_preset="default-release",
        binary_name="smashset",
    ),
    "macos": TargetSpec(
        name="macos",
        debug_preset="default-debug",
        release_preset="default-release",
        binary_name="smashset",
    ),
    "wasm": TargetSpec(
        name="wasm",
        debug_preset="wasm-debug",
        release_preset="wasm-release",
        binary_name="smashset.js",
        implemented=False,
        pending_note="Browser/WASM preset and shell are scheduled in docs/ROADMAP.md Phase A -> 1.",
    ),
    "android": TargetSpec(
        name="android",
        debug_preset="android-debug",
        release_preset="android-release",
        binary_name="smashset-android.apk",
        implemented=False,
        pending_note="Android Gradle/SDL3 packaging is scheduled in docs/ROADMAP.md Phase A -> 3.",
    ),
}


def load_project_info(path: pathlib.Path = PROJECT_INFO_PATH) -> ProjectInfo:
    if not path.is_file():
        raise BuildToolError(f"Project metadata file not found: {path}")
    raw = json.loads(path.read_text(encoding="utf-8"))
    orig = raw["original_game"]
    links = raw["links"]
    mirrors = tuple(
        AssetMirror(name=m["name"], url=m["url"], note=m["note"])
        for m in raw.get("asset_mirrors", [])
    )
    return ProjectInfo(
        name=raw["name"],
        slug=raw["slug"],
        version=raw["version"],
        license=raw["license"],
        description=raw["description"],
        original_game=OriginalGameInfo(
            title=orig["title"],
            developer=orig["developer"],
            version=orig["version"],
            years=orig["years"],
            executable=orig["executable"],
            license_summary=orig["license_summary"],
        ),
        links=ProjectLinks(
            repository=links["repository"],
            original_site=links["original_site"],
            original_archive=links["original_archive"],
            donations=links["donations"],
        ),
        asset_mirrors=mirrors,
        monorepo_paths=dict(raw.get("monorepo", {}).get("paths", {})),
        raw=raw,
    )


def parse_semver(version: str) -> tuple[int, int, int]:
    match = re.fullmatch(r"(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)", version.strip())
    if not match:
        raise BuildToolError(f"Invalid semantic version '{version}' (expected X.Y.Z).")
    return int(match.group(1)), int(match.group(2)), int(match.group(3))


def bump_semver(current: str, part: str | None = None, explicit: str | None = None) -> str:
    if explicit is not None:
        major, minor, patch = parse_semver(explicit)
        return f"{major}.{minor}.{patch}"
    major, minor, patch = parse_semver(current)
    if part == "major":
        return f"{major + 1}.0.0"
    if part == "minor":
        return f"{major}.{minor + 1}.0"
    if part == "patch":
        return f"{major}.{minor}.{patch + 1}"
    raise BuildToolError("Specify either <major|minor|patch> or --set X.Y.Z.")


def render_meta_block(info: ProjectInfo) -> str:
    return "\n".join(
        [
            AUTO_META_BEGIN,
            "| Field | Value |",
            "| :--- | :--- |",
            f"| **Version** | `{info.version}` |",
            f"| **License** | `{info.license}` |",
            f"| **Target Original** | *{info.original_game.title}* v{info.original_game.version} ({info.original_game.years}, {info.original_game.developer}) |",
            f"| **Repository** | <{info.links.repository}> |",
            AUTO_META_END,
        ]
    )


def render_links_block(info: ProjectInfo) -> str:
    lines = [
        AUTO_LINKS_BEGIN,
        "| Resource | Link | Notes |",
        "| :--- | :--- | :--- |",
        f"| **SmashSet Forever Repository** | <{info.links.repository}> | Source code, issue tracker, and releases |",
        f"| **Support / Donations** | <{info.links.donations}> | Optional project support page |",
    ]
    for mirror in info.asset_mirrors:
        lines.append(f"| **{mirror.name}** | <{mirror.url}> | {mirror.note} |")
    lines.append(AUTO_LINKS_END)
    return "\n".join(lines)


def replace_marker_block(text: str, begin_marker: str, end_marker: str, replacement: str) -> str:
    pattern = re.compile(
        re.escape(begin_marker) + r".*?" + re.escape(end_marker),
        flags=re.DOTALL,
    )
    if not pattern.search(text):
        return text
    return pattern.sub(lambda _: replacement, text, count=1)


def sync_markdown_files(
    info: ProjectInfo,
    root: pathlib.Path = REPO_ROOT,
    check_only: bool = False,
) -> list[pathlib.Path]:
    targets = [root / "README.md", root / "docs" / "ASSETS.md"]
    meta_block = render_meta_block(info)
    links_block = render_links_block(info)
    changed: list[pathlib.Path] = []

    for doc_path in targets:
        if not doc_path.is_file():
            continue
        original = doc_path.read_text(encoding="utf-8")
        updated = replace_marker_block(original, AUTO_META_BEGIN, AUTO_META_END, meta_block)
        updated = replace_marker_block(updated, AUTO_LINKS_BEGIN, AUTO_LINKS_END, links_block)
        if updated != original:
            changed.append(doc_path)
            if not check_only:
                doc_path.write_text(updated, encoding="utf-8", newline="\n")

    return changed


def default_host_target() -> str:
    system = platform.system().lower()
    if system.startswith("windows"):
        return "win"
    if system.startswith("darwin"):
        return "macos"
    return "linux"


def resolve_targets(requested: str) -> list[str]:
    if requested == "all":
        return list(TARGET_SPECS.keys())
    items = [item.strip().lower() for item in requested.split(",") if item.strip()]
    if not items:
        return [default_host_target()]
    for item in items:
        if item not in TARGET_SPECS:
            raise BuildToolError(
                f"Unknown build target '{item}'. Choose from: {', '.join(TARGET_SPECS)}, all."
            )
    return items


def check_target_host_compatibility(target: str) -> str | None:
    host = default_host_target()
    spec = TARGET_SPECS[target]
    if not spec.implemented:
        return spec.pending_note
    if target != host:
        return (
            f"Native target '{target}' must be built on a '{target}' host or cross-toolchain "
            f"(current host: '{host}')."
        )
    return None


def preset_for(target: str, config: str) -> str:
    spec = TARGET_SPECS[target]
    return spec.debug_preset if config == "debug" else spec.release_preset


def preset_binary_dir(preset_name: str, root: pathlib.Path = REPO_ROOT) -> pathlib.Path:
    presets_file = root / "CMakePresets.json"
    if presets_file.is_file():
        data = json.loads(presets_file.read_text(encoding="utf-8"))
        for cfg in data.get("configurePresets", []):
            if cfg.get("name") == preset_name and "binaryDir" in cfg:
                rel = cfg["binaryDir"].replace("${sourceDir}/", "").replace("${sourceDir}\\", "")
                return (root / rel).resolve()
    return (root / "build" / preset_name).resolve()


def run_cmd(cmd: list[str], cwd: pathlib.Path = REPO_ROOT) -> None:
    print(f"[build.py] $ {' '.join(cmd)}")
    completed = subprocess.run(cmd, cwd=str(cwd), check=False)
    if completed.returncode != 0:
        raise BuildToolError(f"Command failed with exit code {completed.returncode}: {' '.join(cmd)}")


def find_cached_sdl3_dir(root: pathlib.Path = REPO_ROOT) -> pathlib.Path | None:
    candidates = [
        root / "build" / "win-mingw-debug" / "_deps" / "sdl3-src",
        root / "build" / "win-mingw-release" / "_deps" / "sdl3-src",
        root / "build" / "default-debug" / "_deps" / "sdl3-src",
        root / "build" / "default-release" / "_deps" / "sdl3-src",
    ]
    for path in candidates:
        if (path / "CMakeLists.txt").is_file():
            return path
    return None


def is_allowed_bundle_relpath(rel_posix: str) -> bool:
    norm = rel_posix.strip("/")
    lower = norm.lower()
    if not norm or lower.startswith("save/"):
        return False
    return lower == "smashset.exe" or lower.startswith("data/")


def create_sanitized_bundle_zip(source_path: pathlib.Path, out_zip: pathlib.Path) -> tuple[int, bool]:
    """Collect original Data/ and SmashSet.exe into a clean ZIP without Save/ or wrappers."""
    out_zip.parent.mkdir(parents=True, exist_ok=True)
    entries: dict[str, bytes] = {}

    if source_path.is_dir():
        root_dir = source_path
        if not (root_dir / "Data").is_dir() and root_dir.name.lower() == "data":
            root_dir = root_dir.parent
        for file_path in sorted(root_dir.rglob("*")):
            if not file_path.is_file():
                continue
            rel = file_path.relative_to(root_dir).as_posix()
            if is_allowed_bundle_relpath(rel):
                entries[rel] = file_path.read_bytes()
    elif source_path.is_file():
        with zipfile.ZipFile(source_path, "r") as zf:
            names = [info.filename for info in zf.infolist() if not info.is_dir()]
            prefix = ""
            if not any(n.replace("\\", "/").lstrip("/").lower().startswith("data/bmp/") for n in names):
                for n in names:
                    clean = n.replace("\\", "/").lstrip("/")
                    idx = clean.lower().find("/data/bmp/")
                    if idx != -1:
                        cand = clean[: idx + 1]
                        if not prefix or len(cand) < len(prefix):
                            prefix = cand
            for info in zf.infolist():
                if info.is_dir():
                    continue
                clean = info.filename.replace("\\", "/").lstrip("/")
                if prefix and clean.lower().startswith(prefix.lower()):
                    clean = clean[len(prefix) :]
                if is_allowed_bundle_relpath(clean):
                    entries[clean] = zf.read(info)
    else:
        raise BuildToolError(f"Private bundle source does not exist: {source_path}")

    has_bmp = any(k.lower().startswith("data/bmp/") for k in entries)
    if not has_bmp:
        raise BuildToolError(
            f"Private bundle source '{source_path}' does not contain Data/BMP assets."
        )

    with zipfile.ZipFile(out_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as out_zf:
        for rel, data in sorted(entries.items()):
            zi = zipfile.ZipInfo(filename=rel, date_time=(2003, 1, 1, 0, 0, 0))
            zi.compress_type = zipfile.ZIP_DEFLATED
            out_zf.writestr(zi, data)

    has_exe = any(k.lower() == "smashset.exe" for k in entries)
    return len(entries), has_exe


def generate_private_bundle_cpp(zip_path: pathlib.Path, out_cpp: pathlib.Path) -> None:
    raw = zip_path.read_bytes()
    total_len = len(raw)
    padded_len = ((total_len + 7) // 8) * 8
    padded = raw + b"\x00" * (padded_len - total_len)
    words = [w[0] for w in struct.iter_unpack("<Q", padded)]

    out_cpp.parent.mkdir(parents=True, exist_ok=True)
    with out_cpp.open("w", encoding="utf-8", newline="\n") as fp:
        fp.write("// GENERATED GITIGNORED PRIVATE BUNDLE — DO NOT COMMIT OR REDISTRIBUTE\n")
        fp.write('#include "core/private_bundle.hpp"\n\n')
        fp.write("#include <array>\n#include <cstddef>\n#include <vector>\n\n")
        fp.write("namespace smashset {\nnamespace {\n\n")
        fp.write(f"inline constexpr std::size_t kPrivateBundleSize = {total_len}U;\n")
        fp.write("constexpr std::uint64_t kPrivateBundleWords[] = {\n")
        for i in range(0, len(words), 6):
            chunk = words[i : i + 6]
            fp.write("    " + ", ".join(f"0x{val:016x}ULL" for val in chunk) + ",\n")
        fp.write("};\n\n")
        fp.write("const std::vector<std::uint8_t>& unpack_private_bundle() {\n")
        fp.write("    static const std::vector<std::uint8_t> decoded = []() {\n")
        fp.write("        std::vector<std::uint8_t> out;\n")
        fp.write("        out.reserve(kPrivateBundleSize);\n")
        fp.write("        for (const std::uint64_t word : kPrivateBundleWords) {\n")
        fp.write("            for (std::size_t shift = 0U; shift < 64U; shift += 8U) {\n")
        fp.write("                if (out.size() >= kPrivateBundleSize) {\n")
        fp.write("                    break;\n")
        fp.write("                }\n")
        fp.write("                out.push_back(static_cast<std::uint8_t>((word >> shift) & 0xFFU));\n")
        fp.write("            }\n")
        fp.write("        }\n")
        fp.write("        return out;\n")
        fp.write("    }();\n")
        fp.write("    return decoded;\n")
        fp.write("}\n\n")
        fp.write("}  // namespace\n\n")
        fp.write("std::span<const std::uint8_t> embedded_private_bundle_bytes() noexcept {\n")
        fp.write("    return unpack_private_bundle();\n")
        fp.write("}\n\n")
        fp.write("bool is_private_bundle_enabled() noexcept {\n")
        fp.write("    return true;\n")
        fp.write("}\n\n")
        fp.write("}  // namespace smashset\n")


def package_public_release(
    info: ProjectInfo,
    target: str,
    config: str,
    binary_dir: pathlib.Path,
    root: pathlib.Path = REPO_ROOT,
) -> pathlib.Path:
    spec = TARGET_SPECS[target]
    bin_path = binary_dir / spec.binary_name
    if not bin_path.is_file():
        raise BuildToolError(f"Expected built binary missing for packaging: {bin_path}")

    dist_dir = root / "dist" / info.version / f"{target}-{config}"
    if dist_dir.exists():
        shutil.rmtree(dist_dir)
    dist_dir.mkdir(parents=True, exist_ok=True)

    staged_files = [
        (bin_path, spec.binary_name),
        (root / "README.md", "README.md"),
        (root / "LICENSE", "LICENSE"),
        (root / "docs" / "ASSETS.md", "ASSETS.md"),
    ]
    for src, dst_name in staged_files:
        if not src.is_file():
            continue
        if src.resolve() == bin_path.resolve() and dst_name == spec.binary_name:
            shutil.copy2(src, dist_dir / dst_name)
            continue
        lower_name = dst_name.lower()
        ext = pathlib.Path(lower_name).suffix
        if lower_name in FORBIDDEN_PUBLIC_PACKAGE_NAMES or ext in FORBIDDEN_PUBLIC_PACKAGE_EXTS:
            raise BuildToolError(f"Refusing to include non-public file in dist/: {dst_name}")
        shutil.copy2(src, dist_dir / dst_name)

    zip_out = root / "dist" / info.version / f"{info.slug}-{info.version}-{target}-{config}.zip"
    if zip_out.exists():
        zip_out.unlink()
    with zipfile.ZipFile(zip_out, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for packaged in sorted(dist_dir.iterdir()):
            if packaged.is_file():
                zf.write(packaged, arcname=packaged.name)

    print(f"[build.py] Packaged asset-free public release: {zip_out}")
    return zip_out


def resolve_smoke_data_source(explicit: str | None, root: pathlib.Path = REPO_ROOT) -> pathlib.Path | None:
    if explicit is not None:
        candidate = pathlib.Path(explicit).resolve()
        return candidate if candidate.exists() else None
    dev_dir = root / "_original_gamefiles"
    if (dev_dir / "Data" / "BMP").is_dir():
        return dev_dir
    return None


def cmd_info(args: argparse.Namespace) -> int:
    info = load_project_info()
    tools_status = {
        name: shutil.which(name) or "<missing>"
        for name in ("cmake", "ninja", "g++", "clang++", "emcc", "gradle")
    }
    if args.json:
        payload = {
            "name": info.name,
            "slug": info.slug,
            "version": info.version,
            "license": info.license,
            "original_game": info.raw["original_game"],
            "links": info.raw["links"],
            "asset_mirrors": info.raw.get("asset_mirrors", []),
            "monorepo": info.monorepo_paths,
            "host_target": default_host_target(),
            "tools": tools_status,
        }
        print(json.dumps(payload, indent=2))
        return 0

    print(f"{info.name} v{info.version} ({info.license})")
    print(f"Target original : {info.original_game.title} v{info.original_game.version} ({info.original_game.years})")
    print(f"Repository      : {info.links.repository}")
    print(f"Original site   : {info.links.original_site}")
    print(f"Original archive: {info.links.original_archive}")
    print(f"Donations       : {info.links.donations}")
    print(f"Host target     : {default_host_target()}")
    print("Tools           : " + ", ".join(f"{k}={PathOrMissing(v)}" for k, v in tools_status.items()))
    print("Monorepo layout : " + ", ".join(f"{k}->{v}" for k, v in info.monorepo_paths.items()))
    return 0


def PathOrMissing(val: str) -> str:
    return "ok" if val != "<missing>" else "missing"


def cmd_sync(args: argparse.Namespace) -> int:
    info = load_project_info()
    changed = sync_markdown_files(info, check_only=args.check)
    if args.check:
        if changed:
            print("[build.py] Drift detected in synced docs:")
            for p in changed:
                print(f"  - {p.relative_to(REPO_ROOT)}")
            return 1
        print("[build.py] All synced docs match config/project_info.json.")
        return 0

    if changed:
        for p in changed:
            print(f"[build.py] Synced {p.relative_to(REPO_ROOT)}")
    else:
        print("[build.py] Synced docs already up to date.")
    return 0


def cmd_bump(args: argparse.Namespace) -> int:
    info = load_project_info()
    new_version = bump_semver(info.version, part=args.part, explicit=args.set_version)
    raw = dict(info.raw)
    raw["version"] = new_version
    PROJECT_INFO_PATH.write_text(json.dumps(raw, indent=2) + "\n", encoding="utf-8", newline="\n")
    print(f"[build.py] Bumped version: {info.version} -> {new_version}")
    if not args.no_sync:
        updated_info = load_project_info()
        changed = sync_markdown_files(updated_info, check_only=False)
        for p in changed:
            print(f"[build.py] Synced {p.relative_to(REPO_ROOT)}")
    return 0


def build_single_target(
    info: ProjectInfo,
    target: str,
    config: str,
    run_tests: bool,
    run_smoke: bool,
    do_package: bool,
    private_bundle: str | None,
) -> None:
    incompat = check_target_host_compatibility(target)
    if incompat is not None:
        raise BuildToolError(incompat)

    if private_bundle and do_package:
        raise BuildToolError(
            "--private-bundle cannot be combined with public --package; "
            f"{PRIVATE_BUILD_BANNER}."
        )

    if private_bundle:
        src_path = pathlib.Path(private_bundle).resolve()
        priv_root = REPO_ROOT / "build" / "private" / f"{target}-{config}"
        bundle_zip = priv_root / "assets_bundle.zip"
        bundle_cpp = priv_root / "generated_private_bundle.cpp"
        cmake_dir = priv_root / "cmake"
        entry_count, has_exe = create_sanitized_bundle_zip(src_path, bundle_zip)
        generate_private_bundle_cpp(bundle_zip, bundle_cpp)
        print(
            f"[build.py] {PRIVATE_BUILD_BANNER}: sanitized {entry_count} original entries "
            f"(SmashSet.exe={'yes' if has_exe else 'no'}) into {bundle_zip.relative_to(REPO_ROOT)}"
        )

        cmake_args = [
            "cmake",
            "-S",
            str(REPO_ROOT),
            "-B",
            str(cmake_dir),
            "-G",
            "Ninja",
            f"-DCMAKE_BUILD_TYPE={'Debug' if config == 'debug' else 'Release'}",
            f"-DSMASHSET_PRIVATE_BUNDLE_CPP={bundle_cpp.as_posix()}",
            "-DSMASHSET_BUILD_TESTS=OFF",
        ]
        if target == "win":
            cmake_args.extend(["-DCMAKE_C_COMPILER=gcc", "-DCMAKE_CXX_COMPILER=g++"])
        cached_sdl3 = find_cached_sdl3_dir()
        if cached_sdl3 is not None:
            cmake_args.append(f"-DFETCHCONTENT_SOURCE_DIR_SDL3={cached_sdl3.as_posix()}")

        run_cmd(cmake_args)
        run_cmd(["cmake", "--build", str(cmake_dir), "--target", "smashset"])

        built_bin = cmake_dir / TARGET_SPECS[target].binary_name
        out_bin = priv_root / f"smashset_private{built_bin.suffix}"
        if built_bin.is_file():
            shutil.copy2(built_bin, out_bin)
            print(f"[build.py] {PRIVATE_BUILD_BANNER} -> {out_bin.relative_to(REPO_ROOT)}")
        return

    preset = preset_for(target, config)
    binary_dir = preset_binary_dir(preset)
    run_cmd(["cmake", "--preset", preset])
    run_cmd(["cmake", "--build", "--preset", preset])

    if run_tests:
        run_cmd(["ctest", "--preset", preset, "--output-on-failure"])

    if run_smoke:
        run_smoke_check(binary_dir / TARGET_SPECS[target].binary_name, data_dir=None)

    if do_package:
        package_public_release(info, target, config, binary_dir)


def run_smoke_check(
    binary_path: pathlib.Path,
    data_dir: str | None,
    lang: str = "ja",
    frames: int = 30,
    play_midi: bool = False,
) -> None:
    if not binary_path.is_file():
        raise BuildToolError(f"Smoke binary not found: {binary_path}")
    resolved_data = resolve_smoke_data_source(data_dir)
    if resolved_data is None:
        print("[build.py] Skipping smoke check: original game assets not present locally.")
        return

    cmd = [
        str(binary_path),
        "--data-dir",
        str(resolved_data),
        "--smoke-frames",
        str(frames),
        "--lang",
        lang,
    ]
    if play_midi:
        cmd.append("--play-midi")
    else:
        cmd.append("--no-audio")
    run_cmd(cmd)


def cmd_build(args: argparse.Namespace) -> int:
    if args.private_bundle and args.package:
        raise BuildToolError(
            f"--private-bundle cannot be combined with public --package; {PRIVATE_BUILD_BANNER}."
        )
    info = load_project_info()
    sync_markdown_files(info, check_only=False)
    is_all = args.target.strip().lower() == "all"
    targets = resolve_targets(args.target)
    built_count = 0
    for target in targets:
        if is_all:
            incompat = check_target_host_compatibility(target)
            if incompat is not None:
                print(f"[build.py] Skipping {target}: {incompat}")
                continue
        build_single_target(
            info=info,
            target=target,
            config=args.config,
            run_tests=args.test,
            run_smoke=args.smoke,
            do_package=args.package,
            private_bundle=args.private_bundle,
        )
        built_count += 1
    if is_all and built_count == 0:
        raise BuildToolError("No compatible targets built for '--target all' on this host.")
    return 0


def cmd_test(args: argparse.Namespace) -> int:
    target = args.target or default_host_target()
    incompat = check_target_host_compatibility(target)
    if incompat is not None:
        raise BuildToolError(incompat)

    preset = preset_for(target, args.config)
    if not args.no_build:
        run_cmd(["cmake", "--preset", preset])
        run_cmd(["cmake", "--build", "--preset", preset])
    run_cmd(["ctest", "--preset", preset, "--output-on-failure"])
    return 0


def cmd_smoke(args: argparse.Namespace) -> int:
    target = default_host_target()
    preset = preset_for(target, args.config)
    binary_dir = preset_binary_dir(preset)
    bin_path = binary_dir / TARGET_SPECS[target].binary_name
    if not bin_path.is_file():
        run_cmd(["cmake", "--preset", preset])
        run_cmd(["cmake", "--build", "--preset", preset, "--target", "smashset"])
    run_smoke_check(
        binary_path=bin_path,
        data_dir=args.data_dir,
        lang=args.lang,
        frames=args.frames,
        play_midi=args.play_midi,
    )
    return 0


def build_arg_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="build.py",
        description="SmashSet Forever monorepo build orchestrator, version manager, and doc sync CLI.",
    )
    sub = parser.add_subparsers(dest="command", required=True)

    p_info = sub.add_parser("info", help="Show version, metadata links, monorepo layout, and toolchain status.")
    p_info.add_argument("--json", action="store_true", help="Output metadata as JSON.")
    p_info.set_defaults(func=cmd_info)

    p_sync = sub.add_parser("sync", help="Propagate config/project_info.json metadata/links into docs.")
    p_sync.add_argument("--check", action="store_true", help="Exit non-zero if synced docs are out of date.")
    p_sync.set_defaults(func=cmd_sync)

    p_bump = sub.add_parser("bump", help="Bump semantic version in config/project_info.json and sync docs.")
    p_bump.add_argument("part", nargs="?", choices=["major", "minor", "patch"], help="Semver component to increment.")
    p_bump.add_argument("--set", dest="set_version", help="Explicit version string X.Y.Z.")
    p_bump.add_argument("--no-sync", action="store_true", help="Skip updating markdown docs after bump.")
    p_bump.set_defaults(func=cmd_bump)

    p_build = sub.add_parser("build", help="Configure and build one or more targets cleanly.")
    p_build.add_argument(
        "-t",
        "--target",
        default=default_host_target(),
        help="Target platform (win, linux, macos, wasm, android, all, or comma-separated).",
    )
    p_build.add_argument(
        "-c",
        "--config",
        choices=["debug", "release"],
        default="debug",
        help="Build configuration (default: debug).",
    )
    p_build.add_argument("--test", action="store_true", help="Run CTest suite after building.")
    p_build.add_argument("--smoke", action="store_true", help="Run 30-frame smoke verification when local assets exist.")
    p_build.add_argument(
        "--package",
        action="store_true",
        help="Emit asset-free distributable zip under dist/<version>/ (rejected for private builds).",
    )
    p_build.add_argument(
        "--private-bundle",
        metavar="DIR_OR_ZIP",
        help="Opt-in personal build bundling your own Data/ & SmashSet.exe inside gitignored build/private/.",
    )
    p_build.set_defaults(func=cmd_build)

    p_test = sub.add_parser("test", help="Build (unless --no-build) and run the CTest unit test suite.")
    p_test.add_argument("-t", "--target", default=default_host_target(), help="Target platform (default: host).")
    p_test.add_argument("-c", "--config", choices=["debug", "release"], default="debug", help="Build configuration.")
    p_test.add_argument("--no-build", action="store_true", help="Run CTest without re-running CMake build.")
    p_test.set_defaults(func=cmd_test)

    p_smoke = sub.add_parser("smoke", help="Run deterministic SDL3 smoke verification against local assets.")
    p_smoke.add_argument("-c", "--config", choices=["debug", "release"], default="release", help="Build configuration.")
    p_smoke.add_argument("--data-dir", help="Explicit game directory or SmashSet.zip archive.")
    p_smoke.add_argument("--lang", choices=["en", "ja"], default="ja", help="Language for smoke verification.")
    p_smoke.add_argument("--frames", type=int, default=30, help="Frame count (default: 30).")
    p_smoke.add_argument("--play-midi", action="store_true", help="Enable MIDI playback during smoke test.")
    p_smoke.set_defaults(func=cmd_smoke)

    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_arg_parser()
    args = parser.parse_args(argv)
    try:
        return int(args.func(args))
    except BuildToolError as exc:
        print(f"[build.py] Error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
