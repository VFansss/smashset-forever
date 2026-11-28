#!/usr/bin/env python3
"""Pure Python stdlib monorepo build orchestrator, interactive CLI, and metadata sync tool.

Zero external dependencies: uses only Python 3 standard library modules (argparse, dataclasses,
json, pathlib, platform, re, shutil, struct, subprocess, sys, typing, zipfile).
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass
import functools
import http.server
import json
import os
import pathlib
import platform
import re
import shlex
import shutil
import struct
import subprocess
import sys
from typing import Callable
import zipfile


REPO_ROOT = pathlib.Path(__file__).resolve().parent
PROJECT_INFO_PATH = REPO_ROOT / "config" / "project_info.json"
BUILD_PROFILES_PATH = REPO_ROOT / "config" / "build_profiles.json"

AUTO_META_BEGIN = "<!-- BEGIN:AUTO_PROJECT_META -->"
AUTO_META_END = "<!-- END:AUTO_PROJECT_META -->"
AUTO_DOWNLOAD_BEGIN = "<!-- BEGIN:AUTO_DOWNLOAD_LINKS -->"
AUTO_DOWNLOAD_END = "<!-- END:AUTO_DOWNLOAD_LINKS -->"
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
    ".exe",  # Only the freshly compiled target binary is whitelisted explicitly.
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
class ProjectLink:
    id: str
    type: str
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
    links: tuple[ProjectLink, ...]
    monorepo_paths: dict[str, str]
    raw: dict

    def links_by_type(self, link_type: str | None = None) -> tuple[ProjectLink, ...]:
        if link_type is None:
            return self.links
        needle = link_type.strip().lower()
        return tuple(link for link in self.links if link.type.lower() == needle)

    def available_link_types(self) -> tuple[str, ...]:
        seen: list[str] = []
        for link in self.links:
            if link.type not in seen:
                seen.append(link.type)
        return tuple(seen)

    def primary_url(self, link_type: str, default: str = "") -> str:
        matches = self.links_by_type(link_type)
        return matches[0].url if matches else default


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
    raw_links = raw.get("links", [])
    if not isinstance(raw_links, list):
        raise BuildToolError("'links' in config/project_info.json must be a JSON array.")
    links = tuple(
        ProjectLink(
            id=entry["id"],
            type=entry["type"],
            name=entry["name"],
            url=entry["url"],
            note=entry.get("note", ""),
        )
        for entry in raw_links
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
        links=links,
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


def resolve_configs(config: str) -> list[str]:
    normalized = config.strip().lower()
    if normalized == "debug":
        return ["debug"]
    if normalized == "release":
        return ["release"]
    if normalized == "both":
        return ["debug", "release"]
    raise BuildToolError(
        f"Unknown build configuration '{config}'. Choose from: debug, release, both."
    )


def render_meta_block(info: ProjectInfo) -> str:
    repo_url = info.primary_url("repository")
    lines = [
        AUTO_META_BEGIN,
        "| Field | Value |",
        "| :--- | :--- |",
        f"| **Version** | `{info.version}` |",
        f"| **License** | `{info.license}` |",
        f"| **Target Original** | *{info.original_game.title}* v{info.original_game.version} ({info.original_game.years}, {info.original_game.developer}) |",
        f"| **Repository** | <{repo_url}> |",
    ]
    # Surface where to obtain the original game right in the top table.
    for link in info.links_by_type("download"):
        lines.append(f"| **⬇️ Download Original Game** | [{link.name}]({link.url}) — {link.note} |")
    lines.append(AUTO_META_END)
    return "\n".join(lines)


def render_download_links_block(info: ProjectInfo) -> str:
    lines = [
        AUTO_DOWNLOAD_BEGIN,
        "| Mirror / Source | Link | Notes |",
        "| :--- | :--- | :--- |",
    ]
    for link in info.links_by_type("download"):
        lines.append(f"| **{link.name}** | <{link.url}> | {link.note} |")
    lines.append(AUTO_DOWNLOAD_END)
    return "\n".join(lines)


def render_links_block(info: ProjectInfo) -> str:
    lines = [
        AUTO_LINKS_BEGIN,
        "| Type | Resource | Link | Notes |",
        "| :--- | :--- | :--- | :--- |",
    ]
    for link in info.links:
        lines.append(f"| `{link.type}` | **{link.name}** | <{link.url}> | {link.note} |")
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


def web_project_info_payload(info: ProjectInfo) -> dict:
    return {
        "name": info.name,
        "slug": info.slug,
        "version": info.version,
        "license": info.license,
        "description": info.description,
        "original_game": info.raw["original_game"],
        "links": [
            {
                "id": link.id,
                "type": link.type,
                "name": link.name,
                "url": link.url,
                "note": link.note,
            }
            for link in info.links
        ],
    }


def sync_web_project_info(
    info: ProjectInfo,
    root: pathlib.Path = REPO_ROOT,
    check_only: bool = False,
) -> pathlib.Path | None:
    web_dir = root / "web"
    if not web_dir.is_dir():
        return None
    target = web_dir / "project_info.json"
    rendered = json.dumps(web_project_info_payload(info), indent=2) + "\n"
    original = target.read_text(encoding="utf-8") if target.is_file() else ""
    if rendered != original:
        if not check_only:
            target.write_text(rendered, encoding="utf-8", newline="\n")
        return target
    return None


def sync_markdown_files(
    info: ProjectInfo,
    root: pathlib.Path = REPO_ROOT,
    check_only: bool = False,
) -> list[pathlib.Path]:
    targets = [root / "README.md", root / "docs" / "ASSETS.md"]
    meta_block = render_meta_block(info)
    downloads_block = render_download_links_block(info)
    links_block = render_links_block(info)
    changed: list[pathlib.Path] = []

    for doc_path in targets:
        if not doc_path.is_file():
            continue
        original = doc_path.read_text(encoding="utf-8")
        updated = replace_marker_block(original, AUTO_META_BEGIN, AUTO_META_END, meta_block)
        updated = replace_marker_block(
            updated, AUTO_DOWNLOAD_BEGIN, AUTO_DOWNLOAD_END, downloads_block
        )
        updated = replace_marker_block(updated, AUTO_LINKS_BEGIN, AUTO_LINKS_END, links_block)
        if updated != original:
            changed.append(doc_path)
            if not check_only:
                doc_path.write_text(updated, encoding="utf-8", newline="\n")

    web_changed = sync_web_project_info(info, root=root, check_only=check_only)
    if web_changed is not None:
        changed.append(web_changed)

    return changed


def default_host_target() -> str:
    system = platform.system().lower()
    if system.startswith("windows"):
        return "win"
    if system.startswith("darwin"):
        return "macos"
    return "linux"


def resolve_targets(requested: str) -> list[str]:
    if requested.strip().lower() == "all":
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


def find_emsdk_root() -> pathlib.Path | None:
    candidates: list[pathlib.Path] = []
    env_emsdk = os.environ.get("EMSDK")
    if env_emsdk:
        candidates.append(pathlib.Path(env_emsdk))
    for exe_name in ("emcc", "emcc.exe", "emcc.bat"):
        which_emcc = shutil.which(exe_name)
        if which_emcc:
            p = pathlib.Path(which_emcc).resolve()
            if p.parent.name == "emscripten" and p.parent.parent.name == "upstream":
                candidates.append(p.parent.parent.parent)
    candidates.append(pathlib.Path.home() / "tools" / "emsdk")
    candidates.append(pathlib.Path.home() / "emsdk")

    for cand in candidates:
        if (cand / "upstream" / "emscripten" / "cmake" / "Modules" / "Platform" / "Emscripten.cmake").is_file():
            return cand.resolve()
    return None


def find_emcc_executable() -> str | None:
    for name in ("emcc", "emcc.exe", "emcc.bat"):
        found = shutil.which(name)
        if found:
            return found
    emsdk = find_emsdk_root()
    if emsdk is not None:
        up = emsdk / "upstream" / "emscripten"
        for name in ("emcc.exe", "emcc.bat", "emcc"):
            candidate = up / name
            if candidate.is_file():
                return str(candidate)
    return None


def emsdk_toolchain_file(emsdk_root: pathlib.Path) -> pathlib.Path:
    return (
        emsdk_root
        / "upstream"
        / "emscripten"
        / "cmake"
        / "Modules"
        / "Platform"
        / "Emscripten.cmake"
    )


def emsdk_subprocess_env(emsdk_root: pathlib.Path) -> dict[str, str]:
    env = os.environ.copy()
    env["EMSDK"] = emsdk_root.as_posix()
    path_entries: list[str] = [
        str(emsdk_root),
        str(emsdk_root / "upstream" / "emscripten"),
        str(emsdk_root / "upstream" / "bin"),
    ]

    node_root = emsdk_root / "node"
    if node_root.is_dir():
        for exe in sorted(node_root.rglob("node.exe")) + sorted(node_root.rglob("node")):
            if exe.is_file():
                env["EMSDK_NODE"] = str(exe)
                path_entries.insert(0, str(exe.parent))
                break

    py_root = emsdk_root / "python"
    if py_root.is_dir():
        for exe in sorted(py_root.rglob("python.exe")) + sorted(py_root.rglob("python3")):
            if exe.is_file():
                env["EMSDK_PYTHON"] = str(exe)
                path_entries.insert(0, str(exe.parent))
                break

    existing_path = env.get("PATH", "")
    env["PATH"] = os.pathsep.join(path_entries + ([existing_path] if existing_path else []))
    return env


def check_target_host_compatibility(target: str) -> str | None:
    host = default_host_target()
    spec = TARGET_SPECS[target]
    if not spec.implemented:
        return spec.pending_note
    if target == "wasm":
        if find_emsdk_root() is None:
            return "Emscripten SDK (emsdk) not found; install per docs/WASM.md or set EMSDK."
        return None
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


def run_cmd(
    cmd: list[str],
    cwd: pathlib.Path = REPO_ROOT,
    env: dict[str, str] | None = None,
) -> None:
    print(f"[build.py] $ {' '.join(cmd)}")
    completed = subprocess.run(cmd, cwd=str(cwd), env=env, check=False)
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


def find_cached_tinysoundfont_dir(root: pathlib.Path = REPO_ROOT) -> pathlib.Path | None:
    candidates = [
        root / "build" / "win-mingw-debug" / "_deps" / "tinysoundfont-src",
        root / "build" / "win-mingw-release" / "_deps" / "tinysoundfont-src",
        root / "build" / "default-debug" / "_deps" / "tinysoundfont-src",
        root / "build" / "default-release" / "_deps" / "tinysoundfont-src",
    ]
    for path in candidates:
        if (path / "tsf.h").is_file():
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


def stage_wasm_site(
    info: ProjectInfo,
    cmake_dir: pathlib.Path,
    site_dir: pathlib.Path,
    root: pathlib.Path = REPO_ROOT,
    single_file: bool = False,
) -> pathlib.Path:
    web_dir = root / "web"
    js_path = cmake_dir / "smashset.js"
    wasm_path = cmake_dir / "smashset.wasm"
    if not js_path.is_file():
        raise BuildToolError(f"Missing compiled WASM loader: {js_path}")
    if not single_file and not wasm_path.is_file():
        raise BuildToolError(f"Missing compiled WASM binary: {wasm_path}")

    index_src = web_dir / "index.html"
    style_src = web_dir / "style.css"
    app_src = web_dir / "app.js"
    for required in (index_src, style_src, app_src):
        if not required.is_file():
            raise BuildToolError(f"Missing web shell file: {required}")

    if site_dir.exists():
        shutil.rmtree(site_dir)
    site_dir.mkdir(parents=True, exist_ok=True)

    meta_json = json.dumps(web_project_info_payload(info), indent=2) + "\n"

    if single_file:
        html_text = index_src.read_text(encoding="utf-8")
        css_text = re.sub(
            r"</style",
            r"<\/style",
            style_src.read_text(encoding="utf-8"),
            flags=re.IGNORECASE,
        )
        smashset_js = re.sub(
            r"</script",
            r"<\/script",
            js_path.read_text(encoding="utf-8"),
            flags=re.IGNORECASE,
        )
        app_js = re.sub(
            r"</script",
            r"<\/script",
            app_src.read_text(encoding="utf-8"),
            flags=re.IGNORECASE,
        )
        inline_meta = json.dumps(web_project_info_payload(info))
        inline_meta = re.sub(r"</script", r"<\/script", inline_meta, flags=re.IGNORECASE)

        html_text = re.sub(
            r'<link\s+rel="stylesheet"\s+href="\.\/style\.css"\s*/?>',
            lambda _m: f"<style>\n{css_text}\n</style>",
            html_text,
            count=1,
        )
        html_text = re.sub(
            r'<script\s+src="\.\/smashset\.js"\s*>\s*</script>',
            lambda _m: (
                f"<script>\nwindow.SMASHSET_PROJECT_INFO = {inline_meta};\n</script>\n"
                f"<script>\n{smashset_js}\n</script>"
            ),
            html_text,
            count=1,
        )
        html_text = re.sub(
            r'<script\s+src="\.\/app\.js"\s*>\s*</script>',
            lambda _m: f"<script>\n{app_js}\n</script>",
            html_text,
            count=1,
        )

        (site_dir / "index.html").write_text(html_text, encoding="utf-8", newline="\n")
        return site_dir

    shutil.copy2(index_src, site_dir / "index.html")
    shutil.copy2(style_src, site_dir / "style.css")
    shutil.copy2(app_src, site_dir / "app.js")
    (site_dir / "project_info.json").write_text(meta_json, encoding="utf-8", newline="\n")
    shutil.copy2(js_path, site_dir / "smashset.js")
    shutil.copy2(wasm_path, site_dir / "smashset.wasm")
    return site_dir


def package_public_release(
    info: ProjectInfo,
    target: str,
    config: str,
    binary_dir: pathlib.Path,
    root: pathlib.Path = REPO_ROOT,
    single_file: bool = False,
) -> pathlib.Path:
    spec = TARGET_SPECS[target]
    suffix = "-singlefile" if (target == "wasm" and single_file) else ""
    dist_dir = root / "dist" / info.version / f"{target}-{config}{suffix}"
    if dist_dir.exists():
        shutil.rmtree(dist_dir)
    dist_dir.mkdir(parents=True, exist_ok=True)

    staged_files: list[tuple[pathlib.Path, str, bool]] = []
    if target == "wasm":
        site_dir = binary_dir / "site"
        if not site_dir.is_dir():
            raise BuildToolError(f"Expected staged WASM site directory missing: {site_dir}")
        for site_item in sorted(site_dir.iterdir()):
            if site_item.is_file():
                staged_files.append((site_item, site_item.name, True))
    else:
        bin_path = binary_dir / spec.binary_name
        if not bin_path.is_file():
            raise BuildToolError(f"Expected built binary missing for packaging: {bin_path}")
        staged_files.append((bin_path, spec.binary_name, True))

    staged_files.extend(
        [
            (root / "README.md", "README.md", False),
            (root / "LICENSE", "LICENSE", False),
            (root / "docs" / "ASSETS.md", "ASSETS.md", False),
            (root / "docs" / "THIRD_PARTY_LICENSES.md", "THIRD_PARTY_LICENSES.md", False),
        ]
    )

    for src, dst_name, is_build_output in staged_files:
        if not src.is_file():
            continue
        lower_name = dst_name.lower()
        ext = pathlib.Path(lower_name).suffix
        if is_build_output and target != "wasm" and dst_name == spec.binary_name:
            shutil.copy2(src, dist_dir / dst_name)
            continue
        if lower_name in FORBIDDEN_PUBLIC_PACKAGE_NAMES or ext in FORBIDDEN_PUBLIC_PACKAGE_EXTS:
            raise BuildToolError(f"Refusing to include non-public file in dist/: {dst_name}")
        shutil.copy2(src, dist_dir / dst_name)

    zip_out = (
        root / "dist" / info.version / f"{info.slug}-{info.version}-{target}-{config}{suffix}.zip"
    )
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


def _tool_status_label(val: str) -> str:
    return "ok" if val != "<missing>" else "missing"


def cmd_info(args: argparse.Namespace) -> int:
    info = load_project_info()
    link_filter = getattr(args, "link_type", None)
    selected_links = info.links_by_type(link_filter)
    emsdk_root = find_emsdk_root()
    tools_status = {
        name: shutil.which(name) or "<missing>"
        for name in ("cmake", "ninja", "g++", "clang++", "emcc", "gradle")
    }
    if tools_status["emcc"] == "<missing>":
        emcc_found = find_emcc_executable()
        if emcc_found is not None:
            tools_status["emcc"] = emcc_found

    if args.json:
        payload = {
            "name": info.name,
            "slug": info.slug,
            "version": info.version,
            "license": info.license,
            "original_game": info.raw["original_game"],
            "available_link_types": list(info.available_link_types()),
            "links_filter": link_filter,
            "links": [
                {
                    "id": link.id,
                    "type": link.type,
                    "name": link.name,
                    "url": link.url,
                    "note": link.note,
                }
                for link in selected_links
            ],
            "monorepo": info.monorepo_paths,
            "host_target": default_host_target(),
            "emsdk_root": str(emsdk_root) if emsdk_root is not None else None,
            "tools": tools_status,
        }
        print(json.dumps(payload, indent=2))
        return 0

    print(f"{info.name} v{info.version} ({info.license})")
    print(f"Target original : {info.original_game.title} v{info.original_game.version} ({info.original_game.years})")
    print(f"Repository      : {info.primary_url('repository')}")
    print(f"Host target     : {default_host_target()}")
    if emsdk_root is not None:
        print(f"EMSDK root      : {emsdk_root}")
    print("Link types      : " + ", ".join(info.available_link_types()))
    if link_filter:
        print(f"Links (type={link_filter}):")
    else:
        print("Links:")
    if not selected_links:
        print("  (no links matched filter)")
    else:
        for link in selected_links:
            print(f"  [{link.type}] {link.name}: {link.url}")
    print("Tools           : " + ", ".join(f"{k}={_tool_status_label(v)}" for k, v in tools_status.items()))
    print("Monorepo layout : " + ", ".join(f"{k}->{v}" for k, v in info.monorepo_paths.items()))
    return 0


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


RELEASE_TAG_RE = re.compile(
    r"v(?P<version>(?:0|[1-9]\d*)\.(?:0|[1-9]\d*)\.(?:0|[1-9]\d*))(?:-(?P<pre>[0-9A-Za-z]+(?:\.[0-9A-Za-z]+)*))?"
)


def check_release_tag(tag: str, info: ProjectInfo) -> tuple[str, str | None]:
    """Validates a release tag against config/project_info.json.

    Accepts `vX.Y.Z` (stable) or `vX.Y.Z-<pre>` (preview, e.g. v0.2.0-rc.1); X.Y.Z must equal the
    project version. Returns (version, prerelease_suffix_or_None).
    """
    tag = tag.strip()
    if tag.startswith("refs/tags/"):
        tag = tag[len("refs/tags/"):]
    match = RELEASE_TAG_RE.fullmatch(tag)
    if not match:
        raise BuildToolError(f"Release tag '{tag}' must look like vX.Y.Z or vX.Y.Z-rc.N.")
    tag_version = match.group("version")
    if tag_version != info.version:
        raise BuildToolError(
            f"Release tag '{tag}' does not match config/project_info.json version '{info.version}'. "
            "Run 'py build.py bump ...', commit, and tag that commit instead."
        )
    return tag_version, match.group("pre")


def cmd_check_version(args: argparse.Namespace) -> int:
    info = load_project_info()
    version, pre = check_release_tag(args.tag, info)
    if sync_markdown_files(info, check_only=True):
        raise BuildToolError("Synced docs are out of date; run 'py build.py sync' and commit before releasing.")
    kind = f"preview '-{pre}'" if pre else "stable"
    print(f"[build.py] Release tag OK ({kind}): matches config/project_info.json version {version}.")
    github_output = os.environ.get("GITHUB_OUTPUT")
    if github_output:
        with open(github_output, "a", encoding="utf-8") as fh:
            fh.write(f"version={version}\nprerelease={'true' if pre else 'false'}\n")
    return 0


def build_single_target(
    info: ProjectInfo,
    target: str,
    config: str,
    run_tests: bool,
    run_smoke: bool,
    do_package: bool,
    private_bundle: str | None,
    single_file: bool = False,
) -> None:
    if single_file and target != "wasm":
        raise BuildToolError("--single-file is only supported with '--target wasm'.")

    incompat = check_target_host_compatibility(target)
    if incompat is not None:
        raise BuildToolError(incompat)

    if private_bundle and do_package:
        raise BuildToolError(
            "--private-bundle cannot be combined with public --package; "
            f"{PRIVATE_BUILD_BANNER}."
        )

    emsdk_root = find_emsdk_root() if target == "wasm" else None
    cmd_env = emsdk_subprocess_env(emsdk_root) if emsdk_root is not None else None
    cmake_build_type = "Debug" if config == "debug" else "Release"

    if private_bundle:
        src_path = pathlib.Path(private_bundle).resolve()
        suffix = "-singlefile" if (target == "wasm" and single_file) else ""
        priv_root = REPO_ROOT / "build" / "private" / f"{target}-{config}{suffix}"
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
            f"-DCMAKE_BUILD_TYPE={cmake_build_type}",
            f"-DSMASHSET_PRIVATE_BUNDLE_CPP={bundle_cpp.as_posix()}",
            "-DSMASHSET_BUILD_TESTS=OFF",
        ]
        if target == "wasm":
            assert emsdk_root is not None
            cmake_args.append(
                f"-DCMAKE_TOOLCHAIN_FILE={emsdk_toolchain_file(emsdk_root).as_posix()}"
            )
            cmake_args.append(
                f"-DSMASHSET_WASM_SINGLE_FILE={'ON' if single_file else 'OFF'}"
            )
        elif target == "win":
            cmake_args.extend(["-DCMAKE_C_COMPILER=gcc", "-DCMAKE_CXX_COMPILER=g++"])
        cached_sdl3 = find_cached_sdl3_dir()
        if cached_sdl3 is not None:
            cmake_args.append(f"-DFETCHCONTENT_SOURCE_DIR_SDL3={cached_sdl3.as_posix()}")
        cached_tsf = find_cached_tinysoundfont_dir()
        if cached_tsf is not None:
            cmake_args.append(f"-DFETCHCONTENT_SOURCE_DIR_TINYSOUNDFONT={cached_tsf.as_posix()}")

        run_cmd(cmake_args, env=cmd_env)
        run_cmd(["cmake", "--build", str(cmake_dir), "--target", "smashset"], env=cmd_env)

        if target == "wasm":
            site_dir = stage_wasm_site(
                info=info,
                cmake_dir=cmake_dir,
                site_dir=priv_root / "site",
                single_file=single_file,
            )
            print(f"[build.py] {PRIVATE_BUILD_BANNER} -> {site_dir.relative_to(REPO_ROOT)}")
            return

        built_bin = cmake_dir / TARGET_SPECS[target].binary_name
        out_bin = priv_root / f"smashset_private{built_bin.suffix}"
        if built_bin.is_file():
            shutil.copy2(built_bin, out_bin)
            print(f"[build.py] {PRIVATE_BUILD_BANNER} -> {out_bin.relative_to(REPO_ROOT)}")
        return

    if target == "wasm":
        assert emsdk_root is not None
        binary_dir = (
            (REPO_ROOT / "build" / f"wasm-{config}-singlefile").resolve()
            if single_file
            else preset_binary_dir(preset_for(target, config))
        )
        cmake_args = [
            "cmake",
            "-S",
            str(REPO_ROOT),
            "-B",
            str(binary_dir),
            "-G",
            "Ninja",
            f"-DCMAKE_BUILD_TYPE={cmake_build_type}",
            f"-DCMAKE_TOOLCHAIN_FILE={emsdk_toolchain_file(emsdk_root).as_posix()}",
            "-DSMASHSET_BUILD_TESTS=OFF",
            f"-DSMASHSET_WASM_SINGLE_FILE={'ON' if single_file else 'OFF'}",
        ]
        cached_sdl3 = find_cached_sdl3_dir()
        if cached_sdl3 is not None:
            cmake_args.append(f"-DFETCHCONTENT_SOURCE_DIR_SDL3={cached_sdl3.as_posix()}")
        cached_tsf = find_cached_tinysoundfont_dir()
        if cached_tsf is not None:
            cmake_args.append(f"-DFETCHCONTENT_SOURCE_DIR_TINYSOUNDFONT={cached_tsf.as_posix()}")

        run_cmd(cmake_args, env=cmd_env)
        run_cmd(["cmake", "--build", str(binary_dir), "--target", "smashset"], env=cmd_env)
        site_dir = stage_wasm_site(
            info=info,
            cmake_dir=binary_dir,
            site_dir=binary_dir / "site",
            single_file=single_file,
        )
        print(f"[build.py] Staged WASM web shell: {site_dir.relative_to(REPO_ROOT)}")
        if single_file:
            print(f"[build.py] Offline HTML ready: {(site_dir / 'index.html').relative_to(REPO_ROOT)}")
        else:
            print(f"[build.py] Serve locally with: py build.py serve -c {config}")

        if run_tests:
            print("[build.py] Note: CTest unit tests run on native host targets (SMASHSET_BUILD_TESTS=OFF for wasm).")
        if run_smoke:
            print("[build.py] Note: Desktop --smoke is skipped for wasm; verify live in a browser or via 'py build.py serve'.")
        if do_package:
            package_public_release(info, target, config, binary_dir, single_file=single_file)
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


PROFILE_STEP_KEYS = {"target", "config", "test", "smoke", "package", "single_file"}


@dataclass(frozen=True)
class ProfileStep:
    target: str
    config: str
    test: bool = False
    smoke: bool = False
    package: bool = False
    single_file: bool = False


def load_build_profiles(path: pathlib.Path = BUILD_PROFILES_PATH) -> dict[str, tuple[str, list[ProfileStep]]]:
    """Parses config/build_profiles.json into {name: (description, steps)}."""
    if not path.is_file():
        raise BuildToolError(f"Build profiles file not found: {path}")
    raw = json.loads(path.read_text(encoding="utf-8"))
    profiles = raw.get("profiles")
    if not isinstance(profiles, dict) or not profiles:
        raise BuildToolError(f"'profiles' in {path.name} must be a non-empty object.")
    result: dict[str, tuple[str, list[ProfileStep]]] = {}
    for name, body in profiles.items():
        steps_raw = body.get("steps") if isinstance(body, dict) else None
        if not isinstance(steps_raw, list) or not steps_raw:
            raise BuildToolError(f"Profile '{name}' must define a non-empty 'steps' array.")
        steps: list[ProfileStep] = []
        for idx, step in enumerate(steps_raw):
            if not isinstance(step, dict):
                raise BuildToolError(f"Profile '{name}' step {idx} must be an object.")
            unknown = set(step) - PROFILE_STEP_KEYS
            if unknown:
                raise BuildToolError(f"Profile '{name}' step {idx} has unknown keys: {sorted(unknown)}")
            target = str(step.get("target", "")).strip().lower()
            if target == "host":
                target = default_host_target()
            if target not in TARGET_SPECS:
                raise BuildToolError(f"Profile '{name}' step {idx} has unknown target '{target}'.")
            config = str(step.get("config", "release")).strip().lower()
            if config not in ("debug", "release"):
                raise BuildToolError(f"Profile '{name}' step {idx} config must be 'debug' or 'release'.")
            single_file = bool(step.get("single_file", False))
            if single_file and target != "wasm":
                raise BuildToolError(f"Profile '{name}' step {idx}: single_file requires target 'wasm'.")
            steps.append(
                ProfileStep(
                    target=target,
                    config=config,
                    test=bool(step.get("test", False)),
                    smoke=bool(step.get("smoke", False)),
                    package=bool(step.get("package", False)),
                    single_file=single_file,
                )
            )
        result[name] = (str(body.get("description", "")), steps)
    return result


def run_build_profile(info: ProjectInfo, name: str, path: pathlib.Path = BUILD_PROFILES_PATH) -> int:
    profiles = load_build_profiles(path)
    if name not in profiles:
        raise BuildToolError(f"Unknown build profile '{name}'. Available: {', '.join(sorted(profiles))}")
    _, steps = profiles[name]
    built = 0
    for step in steps:
        incompat = check_target_host_compatibility(step.target)
        if incompat is not None:
            print(f"[build.py] Profile '{name}': skipping {step.target}-{step.config}: {incompat}")
            continue
        build_single_target(
            info=info,
            target=step.target,
            config=step.config,
            run_tests=step.test,
            run_smoke=step.smoke,
            do_package=step.package,
            private_bundle=None,
            single_file=step.single_file,
        )
        built += 1
    if built == 0:
        raise BuildToolError(f"Profile '{name}' has no steps buildable on this host.")
    return 0


def cmd_profiles(_args: argparse.Namespace) -> int:
    for name, (desc, steps) in load_build_profiles().items():
        print(f"{name:<10} {desc}")
        for step in steps:
            flags = [k for k in ("test", "smoke", "package", "single_file") if getattr(step, k)]
            print(f"           - {step.target}-{step.config}" + (f" [{', '.join(flags)}]" if flags else ""))
    return 0


def cmd_build(args: argparse.Namespace) -> int:
    if args.private_bundle and args.package:
        raise BuildToolError(
            f"--private-bundle cannot be combined with public --package; {PRIVATE_BUILD_BANNER}."
        )
    info = load_project_info()
    sync_markdown_files(info, check_only=False)
    if args.profile:
        if args.private_bundle:
            raise BuildToolError("--profile cannot be combined with --private-bundle.")
        return run_build_profile(info, args.profile)
    is_all = args.target.strip().lower() == "all"
    targets = resolve_targets(args.target)
    if args.single_file and not is_all and any(t != "wasm" for t in targets):
        raise BuildToolError("--single-file is only supported with '--target wasm'.")

    configs = resolve_configs(args.config)
    built_count = 0
    for target in targets:
        if is_all:
            incompat = check_target_host_compatibility(target)
            if incompat is not None:
                print(f"[build.py] Skipping {target}: {incompat}")
                continue
        use_single_file = bool(args.single_file and target == "wasm")
        for cfg in configs:
            build_single_target(
                info=info,
                target=target,
                config=cfg,
                run_tests=args.test,
                run_smoke=args.smoke,
                do_package=args.package,
                private_bundle=args.private_bundle,
                single_file=use_single_file,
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

    for cfg in resolve_configs(args.config):
        preset = preset_for(target, cfg)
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


class WasmRequestHandler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        ".wasm": "application/wasm",
        ".js": "application/javascript; charset=utf-8",
        ".mjs": "application/javascript; charset=utf-8",
        ".json": "application/json; charset=utf-8",
    }

    def end_headers(self) -> None:
        self.send_header("Cache-Control", "no-store")
        super().end_headers()


def resolve_wasm_site_dir(
    config: str,
    private: bool = False,
    single_file: bool = False,
    root: pathlib.Path = REPO_ROOT,
) -> pathlib.Path:
    suffix = "-singlefile" if single_file else ""
    if private:
        return (root / "build" / "private" / f"wasm-{config}{suffix}" / "site").resolve()
    if single_file:
        return (root / "build" / f"wasm-{config}-singlefile" / "site").resolve()
    return preset_binary_dir(preset_for("wasm", config), root=root) / "site"


def cmd_serve(args: argparse.Namespace) -> int:
    site_dir = resolve_wasm_site_dir(
        config=args.config,
        private=args.private,
        single_file=args.single_file,
    )
    if not site_dir.is_dir():
        raise BuildToolError(
            f"WASM site directory not found: {site_dir}. Run 'py build.py build -t wasm -c {args.config}' first."
        )

    handler = functools.partial(WasmRequestHandler, directory=str(site_dir))
    server = http.server.ThreadingHTTPServer(("127.0.0.1", args.port), handler)
    entry_page = "index.html"
    print(f"[build.py] Serving {site_dir} at http://127.0.0.1:{args.port}/{entry_page}")
    print("[build.py] Press Ctrl+C to stop.")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n[build.py] HTTP server stopped.")
    finally:
        server.server_close()
    return 0


def run_interactive_menu(
    input_fn: Callable[[str], str] = input,
    output_fn: Callable[[str], None] = print,
    dispatch_fn: Callable[[list[str]], int] | None = None,
) -> int:
    """Interactive menu orchestrator loop for human workflows."""
    info = load_project_info()
    host = default_host_target()

    def ask(prompt: str, default: str = "") -> str:
        suffix = f" [{default}]" if default else ""
        raw = input_fn(f"{prompt}{suffix}: ").strip()
        return raw if raw else default

    def ask_choice(prompt: str, default: str, choices: tuple[str, ...]) -> str:
        opts = "/".join(choices)
        while True:
            val = ask(f"{prompt} ({opts})", default).lower()
            if val in choices:
                return val
            output_fn(f"[build.py] Invalid choice '{val}'. Allowed: {', '.join(choices)}.")

    def ask_yes_no(prompt: str, default: bool = False) -> bool:
        hint = "Y/n" if default else "y/N"
        while True:
            raw = input_fn(f"{prompt} [{hint}]: ").strip().lower()
            if not raw:
                return default
            if raw in {"y", "yes"}:
                return True
            if raw in {"n", "no"}:
                return False
            output_fn("[build.py] Please answer 'y' or 'n'.")

    def invoke(cli_args: list[str]) -> int:
        rendered = " ".join(shlex.quote(arg) for arg in cli_args)
        output_fn(f"[build.py] CLI: py build.py {rendered}")
        if dispatch_fn is not None:
            return int(dispatch_fn(cli_args))
        return main(cli_args)

    output_fn(f"=== {info.name} v{info.version} Interactive Orchestrator ===")

    while True:
        output_fn("")
        output_fn("Select an action:")
        output_fn("  1) Build (profile or custom: CMake / CTest / Smoke / Public Package)")
        output_fn("  2) Personal Private Bundle Build (--private-bundle -> build/private/)")
        output_fn("  3) Run Unit Tests")
        output_fn("  4) Run Smoke Test")
        output_fn("  5) Sync Docs & Links")
        output_fn("  6) Bump Version")
        output_fn("  7) Show Project Info & Links")
        output_fn("  8) Serve WASM Build Locally")
        output_fn("  0) Exit")

        try:
            choice = input_fn("Choice [0-8]: ").strip().lower()
        except (EOFError, KeyboardInterrupt):
            output_fn("\n[build.py] Exiting interactive menu.")
            return 0

        if choice in {"0", "q", "quit", "exit"}:
            return 0

        try:
            if choice == "1":
                profiles = load_build_profiles()
                output_fn("Build profiles (config/build_profiles.json):")
                for prof_name, (prof_desc, prof_steps) in profiles.items():
                    step_list = ", ".join(
                        f"{st.target}-{st.config}" + ("-singlefile" if st.single_file else "")
                        for st in prof_steps
                    )
                    output_fn(f"  {prof_name:<10} {prof_desc} [{step_list}]")
                output_fn("  custom     Choose target/config/options manually")
                prof_choice = ask_choice("Profile", "custom", (*profiles.keys(), "custom"))
                if prof_choice != "custom":
                    invoke(["build", "--profile", prof_choice])
                    continue
                target = ask("Target (win/linux/macos/wasm/android/all)", host)
                cfg = ask_choice("Config", "debug", ("debug", "release", "both"))
                single_file = False
                if target.strip().lower() == "wasm":
                    single_file = ask_yes_no(
                        "Build offline single-file HTML (--single-file, file:// compatible)?",
                        default=False,
                    )
                run_tests = ask_yes_no("Run CTest unit tests?", default=True)
                run_smoke = ask_yes_no("Run smoke test when local assets exist?", default=False)
                do_pkg = ask_yes_no("Create asset-free public package in dist/?", default=False)
                cli = ["build", "-t", target, "-c", cfg]
                if single_file:
                    cli.append("--single-file")
                if run_tests:
                    cli.append("--test")
                if run_smoke:
                    cli.append("--smoke")
                if do_pkg:
                    cli.append("--package")
                invoke(cli)
            elif choice == "2":
                target = ask("Target (win/linux/macos/wasm)", host)
                cfg = ask_choice("Config", "release", ("debug", "release", "both"))
                single_file = False
                if target.strip().lower() == "wasm":
                    single_file = ask_yes_no(
                        "Build offline single-file HTML (--single-file)?",
                        default=False,
                    )
                default_bundle = "_original_gamefiles"
                bundle_path = ask("Path to SmashSet directory or .zip", default_bundle)
                cli = ["build", "-t", target, "-c", cfg, "--private-bundle", bundle_path]
                if single_file:
                    cli.append("--single-file")
                invoke(cli)
            elif choice == "3":
                target = ask("Target", host)
                cfg = ask_choice("Config", "debug", ("debug", "release", "both"))
                no_build = ask_yes_no("Skip CMake build step (--no-build)?", default=False)
                cli = ["test", "-t", target, "-c", cfg]
                if no_build:
                    cli.append("--no-build")
                invoke(cli)
            elif choice == "4":
                cfg = ask_choice("Config", "release", ("debug", "release"))
                lang = ask_choice("Language", "ja", ("ja", "en"))
                data_dir = ask("Data directory or .zip (empty for default _original_gamefiles)", "")
                play_midi = ask_yes_no("Enable MIDI playback (--play-midi)?", default=False)
                cli = ["smoke", "-c", cfg, "--lang", lang]
                if data_dir:
                    cli.extend(["--data-dir", data_dir])
                if play_midi:
                    cli.append("--play-midi")
                invoke(cli)
            elif choice == "5":
                check_only = ask_yes_no("Check-only mode without modifying files (--check)?", default=False)
                cli = ["sync"]
                if check_only:
                    cli.append("--check")
                invoke(cli)
            elif choice == "6":
                part = ask_choice("Bump component", "patch", ("patch", "minor", "major", "set"))
                if part == "set":
                    explicit = ask("Explicit SemVer (X.Y.Z)", info.version)
                    invoke(["bump", "--set", explicit])
                else:
                    invoke(["bump", part])
                info = load_project_info()
            elif choice == "7":
                types_hint = ", ".join(info.available_link_types())
                link_type = ask(f"Filter links by type ({types_hint}, empty for all)", "")
                as_json = ask_yes_no("Output JSON?", default=False)
                cli = ["info"]
                if link_type:
                    cli.extend(["--link-type", link_type])
                if as_json:
                    cli.append("--json")
                invoke(cli)
            elif choice == "8":
                cfg = ask_choice("WASM config", "release", ("debug", "release"))
                port = ask("Local HTTP port", "8080")
                private = ask_yes_no("Serve private bundle build?", default=False)
                single_file = ask_yes_no("Serve --single-file build?", default=False)
                cli = ["serve", "-c", cfg, "--port", port]
                if private:
                    cli.append("--private")
                if single_file:
                    cli.append("--single-file")
                invoke(cli)
            else:
                output_fn(f"[build.py] Unknown option '{choice}'. Enter 0-8.")
        except (EOFError, KeyboardInterrupt):
            output_fn("\n[build.py] Cancelled interactive action.")
            return 0
        except BuildToolError as exc:
            output_fn(f"[build.py] Error: {exc}")


def cmd_interactive(_args: argparse.Namespace) -> int:
    return run_interactive_menu()


def build_arg_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="build.py",
        description="SmashSet Forever monorepo build orchestrator, version manager, and doc sync CLI.",
    )
    parser.add_argument(
        "-i",
        "--interactive",
        action="store_true",
        help="Launch the interactive orchestrator menu.",
    )
    sub = parser.add_subparsers(dest="command", required=False)

    p_interactive = sub.add_parser("interactive", help="Launch the interactive orchestrator menu.")
    p_interactive.set_defaults(func=cmd_interactive)

    p_info = sub.add_parser("info", help="Show version, typed metadata links, monorepo layout, and toolchain status.")
    p_info.add_argument("--json", action="store_true", help="Output metadata as JSON.")
    p_info.add_argument("--link-type", help="Filter displayed links by type (e.g. download, donation).")
    p_info.set_defaults(func=cmd_info)

    p_sync = sub.add_parser("sync", help="Propagate config/project_info.json metadata/links into docs.")
    p_sync.add_argument("--check", action="store_true", help="Exit non-zero if synced docs are out of date.")
    p_sync.set_defaults(func=cmd_sync)

    p_bump = sub.add_parser("bump", help="Bump semantic version in config/project_info.json and sync docs.")
    p_bump.add_argument("part", nargs="?", choices=["major", "minor", "patch"], help="Semver component to increment.")
    p_bump.add_argument("--set", dest="set_version", help="Explicit version string X.Y.Z.")
    p_bump.add_argument("--no-sync", action="store_true", help="Skip updating markdown docs after bump.")
    p_bump.set_defaults(func=cmd_bump)

    p_check = sub.add_parser(
        "check-version", help="Fail unless a release tag (vX.Y.Z) matches config/project_info.json."
    )
    p_check.add_argument("tag", help="Tag name or ref, e.g. v0.2.0 or refs/tags/v0.2.0.")
    p_check.set_defaults(func=cmd_check_version)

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
        choices=["debug", "release", "both"],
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
    p_build.add_argument(
        "--single-file",
        action="store_true",
        help="For wasm only: bundle WASM/JS/CSS into a single offline HTML file (-sSINGLE_FILE=1).",
    )
    p_build.add_argument(
        "--profile",
        help="Run a named step list from config/build_profiles.json (overrides -t/-c/--test/--package).",
    )
    p_build.set_defaults(func=cmd_build)

    p_profiles = sub.add_parser("profiles", help="List build profiles defined in config/build_profiles.json.")
    p_profiles.set_defaults(func=cmd_profiles)

    p_serve = sub.add_parser("serve", help="Serve a staged WASM web build over local HTTP.")
    p_serve.add_argument("-c", "--config", choices=["debug", "release"], default="release", help="WASM build config.")
    p_serve.add_argument("-p", "--port", type=int, default=8080, help="Local TCP port (default: 8080).")
    p_serve.add_argument("--private", action="store_true", help="Serve the opt-in private bundle WASM site.")
    p_serve.add_argument("--single-file", action="store_true", help="Serve the --single-file WASM site.")
    p_serve.set_defaults(func=cmd_serve)

    p_test = sub.add_parser("test", help="Build (unless --no-build) and run the CTest unit test suite.")
    p_test.add_argument("-t", "--target", default=default_host_target(), help="Target platform (default: host).")
    p_test.add_argument(
        "-c",
        "--config",
        choices=["debug", "release", "both"],
        default="debug",
        help="Build configuration (default: debug).",
    )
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
    if args.interactive:
        return run_interactive_menu()
    if args.command is None:
        if argv is None and sys.stdin.isatty():
            return run_interactive_menu()
        parser.print_help()
        return 0
    try:
        return int(args.func(args))
    except BuildToolError as exc:
        print(f"[build.py] Error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
