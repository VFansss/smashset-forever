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

That's it. No buttons to press on GitHub.

## What triggers what

| Event | Pipeline | Result |
| :--- | :--- | :--- |
| Push / PR on any branch | CI (`ci-test` profile) | Release build + unit tests. Nothing published. |
| Push to `master` | Web deploy (`ci-web` profile) | Multi-file WASM site published to GitHub Pages. |
| Push of a tag `vX.Y.Z` | Release (`release` profile) | GitHub Release with asset-free packages (Windows, Linux, macOS, Web zip, offline single-file HTML). |

Debug builds and the single-file HTML are never deployed to Pages; the single-file HTML only ships as a release download.

## Rules

- **Tag format**: `v` + exact version from `config/project_info.json` (e.g. `0.2.0` → `v0.2.0`).
- **Version gate**: the release pipeline runs `py build.py check-version <tag>` first and **aborts** if the tag
  does not match `config/project_info.json`, or if synced docs are stale. Run it locally before tagging:
  ```powershell
  py build.py check-version v0.2.0
  ```
- **Tag only commits that are already on `master`** (the bump commit). The tag can be added any time after the
  merge — it's pinned to a commit, not to a branch.
- **Versioning**: [SemVer](https://semver.org/). `fix:` → patch, `feat:` → minor, breaking change → major
  (pre-1.0: breaking changes may go in minor).

## Oops, I messed up

| Problem | Fix |
| :--- | :--- |
| Pushed a tag that doesn't match the version | Pipeline already refused it. Delete the tag: `git tag -d v0.2.0` + `git push origin :refs/tags/v0.2.0`, then bump/commit/tag correctly. |
| Release built but is broken | Don't move or reuse the tag. Fix on master, bump to the next patch (`v0.2.1`), release again. Optionally mark the broken GitHub Release as pre-release or delete it. |
| Forgot to bump before tagging | Same as the first row. |

## Repository protection (GitHub → Settings → Rules → Rulesets)

The repo is public: only collaborators (currently just the owner) can push; everyone else contributes through
forks + pull requests. Rulesets protect `master` and release tags from accidents (including our own):

- **`master`**: block force pushes and deletion; require pull requests and passing CI status checks
  (owner may bypass).
- **Tags `v*`**: only the owner can create them; block updates (moving a tag) and deletion.
