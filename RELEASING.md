# Releasing SmashSet Forever

Quick reference for cutting a release. The version lives in **one place**:
`config/project_info.json` → `"version"`. Everything else (README, docs, CMake, web shell) is synced from it.

## TL;DR

```powershell
# 1. On master, up to date, with everything you want to ship already merged
git switch master
git pull

# 2. Bump the version (patch | minor | major, or --set X.Y.Z) — also syncs docs
py build.py bump minor

# 3. Commit the bump
git commit -am "chore: release 0.2.0"
git push origin master

# 4. Tag THAT commit and push the tag -> the release pipeline starts by itself
git tag v0.2.0
git push origin v0.2.0
```

That's it. No buttons to press on GitHub: the `Create new Release` workflow (`.github/workflows/release.yml`) starts by
itself when the tag reaches GitHub. Follow it in the **Actions** tab.

## What triggers what

| Event | Pipeline | Result |
| :--- | :--- | :--- |
| Push / PR on any branch | CI (`ci-test` profile) | Release build + unit tests. Nothing published. |
| Push to `master` | CI, then Deploy Web | When CI is green, Deploy Web publishes the site CI already built to GitHub Pages (**by design**: the web version is always cutting edge, desktop releases follow tags). Redeploy by hand: Actions -> Deploy Web -> Run workflow. |
| Push of a tag `vX.Y.Z` | Release (`release` + `release-android` profiles) | GitHub Release with asset-free desktop packages: Windows zip (required); macOS best-effort until verified; Linux disabled while in alpha (commented out in `release.yml`); the signed universal Android APK (required; needs the signing secrets, see below). The web build is never released; it lives on GitHub Pages. |
| Push of a tag `vX.Y.Z-rc.N`, or any `v*` tag on a commit not on `master` (e.g. a `dev` branch) | Release | Same packages, published as a GitHub **pre-release** (preview). |

Debug builds and the offline single-file HTML are **local-only** (`py build.py build -t wasm -c release --single-file`):
CI never builds them, Pages never serves them, releases never ship them.

### Preview (pre-release) in one line
Fully automatic — nothing to configure: the pipeline marks the GitHub Release as **pre-release** when the tag has
a suffix (`v0.2.0-rc.1`) **or** the tagged commit is not on `master` (e.g. tagged on `dev`). Otherwise it is a normal
"Latest" release.

## Android signing secrets

The Android APK must be signed with the same key in every release, or players cannot update it. The key never
goes into Git: add it once as repository secrets (Settings -> Secrets and variables -> Actions):

| Secret | Value |
| :--- | :--- |
| `SMASHSET_ANDROID_KEYSTORE_BASE64` | The keystore file, base64-encoded |
| `SMASHSET_ANDROID_KEYSTORE_PASSWORD` | Keystore password |
| `SMASHSET_ANDROID_KEY_ALIAS` | Key alias |
| `SMASHSET_ANDROID_KEY_PASSWORD` | Key password |

From a terminal with the GitHub CLI logged in, in the folder that holds the key (each command reads the value
from the file or asks for it, so nothing ends up in the shell history):

```powershell
gh secret set SMASHSET_ANDROID_KEYSTORE_BASE64 --repo VFansss/smashset-forever --body (Get-Content smashset-forever-release.jks.base64.txt -Raw)
gh secret set SMASHSET_ANDROID_KEYSTORE_PASSWORD --repo VFansss/smashset-forever   # prompts for the value
gh secret set SMASHSET_ANDROID_KEY_ALIAS --repo VFansss/smashset-forever --body smashset-forever
gh secret set SMASHSET_ANDROID_KEY_PASSWORD --repo VFansss/smashset-forever        # prompts for the value
```

The APK (`smashset-forever-X.Y.Z-android-universal-release.apk`) is a **required** release asset, like the
Windows zip: without the secrets the Android job fails and nothing is published. Local signed builds use the
same names as environment variables; see [`BUILDING.md`](BUILDING.md#android-release-signing).

## Version label shown in the game

The title screen and `--version` show `1.0.0` only for a build of the commit tagged `v1.0.0` (matching
`config/project_info.json`) with no local changes. Any other build shows `1.0.0+<short commit>` (e.g. the web
version deployed from `master`), plus `.dirty` when tracked files have uncommitted changes. Computed at build time by
[`cmake/VersionLabel.cmake`](cmake/VersionLabel.cmake); without Git it falls back to the plain version.

## Release notes

The release body opens with a download guide that links to the packages built for the release.
It explains which package to pick and where to get the original game ZIP. GitHub's generated
notes follow, along with **Direct commits on master** when there is a previous release tag.
That section groups non-merge commits pushed straight to `master` into Features (`feat:`),
Fixes (`fix:`) and Other. Preview the direct commits with `py build.py release-notes vX.Y.Z`
after tagging.

## Rules

- **Tag format**: `v` + exact version from `config/project_info.json` (e.g. `0.2.0` → `v0.2.0`).
- **Version gate**: the release pipeline runs `py build.py check-version <tag>` first and **aborts** if the tag
  does not match `config/project_info.json`, or if synced docs are stale. Run it locally before tagging:
  ```powershell
  py build.py check-version v0.2.0
  ```
- **Stable releases**: tag commits that are already on `master` (the bump commit). The tag can be added any time
  after the merge — it's pinned to a commit, not to a branch.
- **Preview releases**: tag a `dev` (or any non-`master`) commit, ideally with a suffix: `v0.2.0-rc.1`, `v0.2.0-rc.2`, ...
  The `X.Y.Z` part must still match `config/project_info.json`. Previews are marked *pre-release* on GitHub and
  are not shown as "Latest". Since tags are immutable, each preview needs a new suffix.
- **Versioning**: [SemVer](https://semver.org/). `fix:` → patch, `feat:` → minor, breaking change → major
  (pre-1.0: breaking changes may go in minor).

## Oops, I messed up

| Problem | Fix |
| :--- | :--- |
| Pushed a tag that doesn't match the version | Pipeline already refused it, nothing was published. Release tags are immutable, so: temporarily disable the `release-tags-immutable` ruleset (Settings → Rules → Rulesets), delete the tag (`git tag -d v0.2.0` + `git push origin :refs/tags/v0.2.0`), re-enable the ruleset, then bump/commit/tag correctly. Avoid this by running `py build.py check-version v0.2.0` before pushing the tag. |
| Release built but is broken | Don't move or reuse the tag. Fix on master, bump to the next patch (`v0.2.1`), release again. Optionally mark the broken GitHub Release as pre-release or delete it. |
| Forgot to bump before tagging | Same as the first row. |

## Repository protection

Active GitHub rulesets are versioned in [`.github/rulesets/`](.github/rulesets/README.md):
`master` cannot be force-pushed or deleted (by anyone), changes go through PRs (owner may bypass),
and `v*` release tags can only be created by the owner and can never be moved or deleted.
