# C++20 Coding Style Guide — SmashSet Forever

## 1. Language Standard & Build Hygiene

- **Standard**: ISO **C++20** (`CMAKE_CXX_STANDARD 20`, `CMAKE_CXX_EXTENSIONS OFF`).
- **Compiler Warnings**: Project targets compile with `-Wall -Wextra -Wpedantic` (GCC/Clang) or `/W4` (MSVC). Keep all first-party targets warning-free.
- **Headers & Guards**: Use `#pragma once` in all `.hpp` headers. Use `.hpp` for headers and `.cpp` for implementation files.
- **Namespaces**: Place all project code inside `namespace smashset` (with sub-namespaces only where warranted, e.g., `smashset::platform`). Never put `using namespace` in header files.

---

## 2. Naming Conventions

| Construct | Style | Example |
| :--- | :--- | :--- |
| Files | `snake_case` | `bmp_loader.hpp`, `asset_locator.cpp` |
| Classes, Structs, Enums | `PascalCase` | `Framebuffer`, `StageStyle`, `Color32` |
| Functions, Methods, Local Variables | `snake_case` | `load_bmp_from_bytes`, `row_stride` |
| Private / Protected Member Fields | `snake_case_` (trailing underscore) | `width_`, `tick_count_` |
| Constants & Enumerators | `kPascalCase` | `kDefaultScreenWidth`, `kFixedTickHz` |
| Macros (avoid where possible) | `SMASHSET_UPPER_SNAKE` | `SMASHSET_REPO_ROOT` |

---

## 3. Types, Memory & Error Handling

- **Fixed-Width Integers**: Use explicit `<cstdint>` types (`std::uint8_t`, `std::int32_t`, `std::uint64_t`) for binary formats, coordinates, pixels, and deterministic simulation state.
- **Span & Views**: Prefer `std::span<const std::uint8_t>` and `std::string_view` for read-only binary/text parsing APIs.
- **Error Handling**: Do not throw exceptions for expected runtime/asset failures. Return `Result<T>` or `std::optional<T>`.
- **RAII**: Manage all resources (heap buffers, SDL objects, MCI handles) through RAII wrappers or smart pointers (`std::unique_ptr`). No raw owning `new`/`delete`.
- **Platform & Core Isolation**: Never include `<windows.h>`, DirectX headers, or `<SDL3/...>` in `src/core/` or `src/game/`.

---

## 4. Determinism & Cross-Platform Rules

- Avoid platform-dependent behavior in simulation logic (`src/core/`, `src/game/`):
  - No `std::rand()` or non-deterministic hash maps (`std::unordered_map` iteration order) in simulation paths.
  - Guard all `cctype`-style operations on `char` by converting to `unsigned char` (critical for Shift-JIS comments in `Data/BMP/Palette`).
  - Always normalize path separators and use case-insensitive lookups via `AssetLocator` when opening original game assets.

---

## 5. Formatting

Formatting is enforced with `.editorconfig` and `.clang-format` (LLVM-based, 4-space indentation, 100-column limit, left-aligned pointers `T* ptr`).
