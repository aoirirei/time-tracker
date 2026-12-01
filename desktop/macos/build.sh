#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
if [[ -x /opt/homebrew/bin/brew ]]; then
  eval "$(/opt/homebrew/bin/brew shellenv)"
elif [[ -x /usr/local/bin/brew ]]; then
  eval "$(/usr/local/bin/brew shellenv)"
fi
if ! command -v cmake >/dev/null; then
  echo 'Не найден CMake. Установите: brew install qt cmake' >&2
  exit 1
fi
QT_PREFIX="${QT_PREFIX_PATH:-}"
if [[ -z "$QT_PREFIX" ]] && command -v brew >/dev/null; then
  QT_PREFIX="$(brew --prefix qt)"
fi
cmake -S "$ROOT/desktop/qt" -B "$ROOT/build/qt" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF ${QT_PREFIX:+"-DCMAKE_PREFIX_PATH=$QT_PREFIX"}
cmake --build "$ROOT/build/qt" --parallel 2
APP="$ROOT/dist/Минута.app"
# Build in a separate directory, then replace the previous application bundle.
mkdir -p "$ROOT/dist"
STAGING=$(mktemp -d "$ROOT/dist/.minuta-qt.XXXXXX")
trap 'rm -rf "$STAGING"' EXIT
cp -R "$ROOT/build/qt/Minuta.app" "$STAGING/Минута.app"
mkdir -p "$STAGING/Минута.app/Contents/Resources"
API_URL="${TRACKER_API_URL:-}"
if [[ -z "$API_URL" && -f "$ROOT/.env" ]]; then
  PORT=$(awk -F= '/^BACKEND_PORT=[0-9]+$/ {print $2}' "$ROOT/.env" | tail -1)
  API_URL="http://127.0.0.1:${PORT:-8080}"
fi
printf '%s\n' "${API_URL:-http://127.0.0.1:8080}" > "$STAGING/Минута.app/Contents/Resources/api-url.txt"
DEPLOY="${QT_PREFIX:+$QT_PREFIX/bin/macdeployqt}"
if [[ -z "$DEPLOY" || ! -x "$DEPLOY" ]]; then
  DEPLOY=$(command -v macdeployqt || true)
fi
QTPATHS="${QT_PREFIX:+$QT_PREFIX/bin/qtpaths}"
if [[ -z "$QTPATHS" || ! -x "$QTPATHS" ]]; then
  QTPATHS=$(command -v qtpaths || true)
fi
if [[ -z "$DEPLOY" || -z "$QTPATHS" ]]; then
  echo 'Не найдены macdeployqt/qtpaths. Укажите QT_PREFIX_PATH.' >&2
  exit 1
fi
# Only Widgets platform plugins are needed. Avoid optional PDF, QML and
# virtual-keyboard plugins from the full Homebrew Qt installation.
PLUGINS=$("$QTPATHS" --plugin-dir)
mkdir -p "$STAGING/Минута.app/Contents/PlugIns/platforms"
for PLATFORM in cocoa offscreen; do
  cp "$PLUGINS/platforms/libq$PLATFORM.dylib" "$STAGING/Минута.app/Contents/PlugIns/platforms/"
done
"$DEPLOY" "$STAGING/Минута.app" -no-plugins \
  "-executable=$STAGING/Минута.app/Contents/PlugIns/platforms/libqcocoa.dylib" \
  "-executable=$STAGING/Минута.app/Contents/PlugIns/platforms/libqoffscreen.dylib"
cat > "$STAGING/Минута.app/Contents/Resources/qt.conf" <<'QTCONF'
[Paths]
Plugins = PlugIns
QTCONF
codesign --force --deep --sign - "$STAGING/Минута.app"
if [[ -d "$APP" ]]; then
  mv "$APP" "$STAGING/previous.app"
fi
mv "$STAGING/Минута.app" "$APP"
echo "Готово: $APP"
