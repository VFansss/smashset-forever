# Packaging & Distribution Templates

This directory holds platform packaging manifests and release helpers used by [`tools/build.py`](../tools/build.py).

Policy reminders (`AGENTS.md`):
- Public distributable packages built under gitignored `dist/` MUST remain **100% asset-free** (containing only the compiled SmashSet Forever binary, documentation, and license).
- Personal opt-in `--private-bundle` builds MUST stay strictly inside gitignored `build/private/` and MUST never be committed or redistributed.
