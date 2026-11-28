#pragma once

namespace smashset::platform {

/// Connects stdout/stderr to a console when one is useful.
///
/// Windows builds are GUI-subsystem executables (no console window on double-click). This attaches to the
/// launching terminal's console when started from one, and opens a new console window when `force_new` is
/// set (`--console`). Redirected output (pipes/files) is left untouched. No-op on other platforms.
void setup_console(bool force_new) noexcept;

}  // namespace smashset::platform
