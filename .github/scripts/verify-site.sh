#!/usr/bin/env bash
# Fails unless the staged WASM site contains exactly the expected asset-free files.
set -euo pipefail

site_dir="${1:?usage: verify-site.sh <site_dir>}"
expected="app.js apple-touch-icon.png audio-probe.html favicon.ico icon-192.png icon-512.png index.html manifest.webmanifest project_info.json service-worker.js smashset.js smashset.wasm style.css"
actual="$(cd "$site_dir" && find . -type f | sed 's|^\./||' | sort | tr '\n' ' ' | sed 's/ $//')"

if [[ "$actual" != "$expected" ]]; then
  echo "::error::Unexpected site contents in $site_dir"
  echo "expected: $expected"
  echo "actual:   $actual"
  exit 1
fi
echo "Site OK: $actual"
