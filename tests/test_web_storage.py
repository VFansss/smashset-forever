"""All GitHub Pages sites of one owner share one browser storage, so every name must be ours and no delete may be global."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
FILES = sorted([*(ROOT / "web").rglob("*.js"), *(ROOT / "web").rglob("*.html"), *(ROOT / "src/platform").glob("*.cpp")])

# The first argument of each call that names something in the browser's storage.
NAMED = re.compile(
    r"(?:(?:local|session)Storage\.(?:getItem|setItem|removeItem)|indexedDB\.(?:open|deleteDatabase)"
    r"|caches\.(?:open|delete)|getFileHandle|getDirectoryHandle|removeEntry)\(\s*([^,)]+)"
)
MOUNT = re.compile(r"FS\.mount\(\s*IDBFS\s*,[^,]*,\s*([^,)]+)\)")
GLOBAL = re.compile(
    r"(?:local|session)Storage\.clear\(|indexedDB\.databases\(|caches\.keys\("
    r"|(?:local|session)Storage\[|Clear-Site-Data"
)


def value(argument: str, text: str) -> str:
    """The literal behind an argument: a quoted text, or a constant of the same file."""
    argument = argument.strip()
    if not argument:
        return "<empty>"
    if argument[0] not in "'\"":
        found = re.search(rf"\b(?:var|let|const)\s+{re.escape(argument)}\s*=\s*(['\"][^'\"]*['\"])", text)
        if not found:
            # Handle simple prefix concatenation like `cachePrefix + "BUILD_DIGEST"`.
            concat = re.search(rf"\b(?:var|let|const)\s+{re.escape(argument)}\s*=\s*([A-Za-z_$][\w$]*)\s*\+", text)
            if concat:
                return value(concat[1], text)
            return f"<unknown: {argument}>"
        argument = found[1]
    return argument.strip("'\"")


def problems(text: str, *, allow_prefixed_cache_cleanup: bool = False) -> list[str]:
    found: list[str] = []
    for match in GLOBAL.finditer(text):
        if (
            allow_prefixed_cache_cleanup
            and match[0] == "caches.keys("
            and re.search(r'cachePrefix\s*=\s*"smashset-forever-', text)
            and re.search(r"\.filter\(\s*\(name\)\s*=>\s*name\.startsWith\(cachePrefix\)", text)
        ):
            continue
        found.append(f"global access: {match[0]}")

    for match in NAMED.finditer(text):
        raw_arg = match[1].strip()
        if (
            allow_prefixed_cache_cleanup
            and match[0].startswith("caches.delete(")
            and raw_arg == "name"
            and re.search(r'cachePrefix\s*=\s*"smashset-forever-', text)
            and re.search(r"\.filter\(\s*\(name\)\s*=>\s*name\.startsWith\(cachePrefix\)", text)
        ):
            continue
        name = value(raw_arg, text)
        if not re.match(r"smashset[-_.]forever[-_.]", name):
            found.append(name)

    for match in MOUNT.finditer(text):
        name = value(match[1], text)
        if not re.match(r"/smashset-forever/", name):
            found.append(name)

    return found


class WebStorageTests(unittest.TestCase):
    def test_every_name_is_ours(self):
        for file in FILES:
            rel = file.relative_to(ROOT).as_posix()
            with self.subTest(file=rel):
                self.assertEqual(
                    problems(
                        file.read_text(encoding="utf-8"),
                        allow_prefixed_cache_cleanup=(rel == "web/service-worker.js"),
                    ),
                    [],
                )

    def test_the_check_sees_the_real_names(self):
        text = "\n".join(file.read_text(encoding="utf-8") for file in FILES)
        self.assertGreaterEqual(len(NAMED.findall(text)), 4)
        self.assertEqual(len(MOUNT.findall(text)), 1)

    def test_page_and_runtime_use_the_same_save_folder(self):
        app_js = (ROOT / "web/app.js").read_text(encoding="utf-8")
        self.assertEqual(value("SAVE_MOUNT", app_js), "/smashset-forever/saves")
        self.assertEqual(value("SAVE_DIR", app_js), "/smashset-forever/saves/Save")
        for cpp in ("src/platform/web_save_data.cpp", "src/platform/main_sdl3.cpp"):
            self.assertIn('"/smashset-forever/saves"', (ROOT / cpp).read_text(encoding="utf-8"), cpp)

    def test_zip_is_not_stored_unless_the_player_asks(self):
        page = (ROOT / "web/index.html").read_text(encoding="utf-8")
        self.assertIn('<input id="remember-zip" type="checkbox" />', page)
        self.assertNotIn('id="remember-zip" type="checkbox" checked', page)

    def test_bad_code_is_refused(self):
        for text in (
            "localStorage.clear()",
            "localStorage.getItem('startFullscreen')",
            "indexedDB.deleteDatabase(name)",
            "var S = '/storage'; FS.mount(IDBFS, {}, S)",
            "caches.keys()",
            "root.removeEntry('SmashSet.zip')",
        ):
            self.assertTrue(problems(text), text)


if __name__ == "__main__":
    unittest.main()
