#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ ! -x "dist/Минута.app/Contents/MacOS/Minuta" || ! -f "dist/Минута.app/Contents/Resources/api-url.txt" ]]; then
  bash desktop/macos/build.sh
fi
open "dist/Минута.app"
