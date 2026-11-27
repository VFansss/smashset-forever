# Android Packaging & Shell (Phase A-3)

This directory is reserved for the **Android** SDL3 build and Kotlin/Java launcher of **SmashSet Forever**.

Planned responsibilities (`docs/ROADMAP.md` Phase A -> `3 - Android`):
- Gradle / NDK bridge wrapping the shared CMake core (`smashset_core` + `smashset_platform` + SDL3)
- Metadata synchronization from `config/project_info.json` (`versionName`, `versionCode`, curated original-archive links)
- Storage Access Framework (SAF) folder or `SmashSet.zip` importer on first run
- Touch overlay + hardware gamepad routing
