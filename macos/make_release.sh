#!/bin/bash
# Creates the release package (.dmg) of XDTS Viewer for Apple Silicon.
# Apple Silicon向けのXDTS Viewerのリリースパッケージ(.dmg)を作成する。
#
# Usage / 使い方: bash macos/make_release.sh [build directory / ビルドフォルダ]
#
# QT_ROOT_DIR must point to Qt (e.g. .../6.12.1/macos), and cmake and ninja must
# be in PATH.
# QT_ROOT_DIRにQtのフォルダ（例 .../6.12.1/macos）を設定し、cmakeとninjaに
# PATHを通しておくこと。
set -euo pipefail

: "${QT_ROOT_DIR:?Set QT_ROOT_DIR to the Qt directory.}"

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "${1:-$ROOT/build}"
BUILD_DIR="$(cd "${1:-$ROOT/build}" && pwd)"
APP="$BUILD_DIR/xdts_viewer.app"
STAGE="$BUILD_DIR/dmg"         # contents of the dmg / dmgの中身
RELEASE_APP="$STAGE/xdts_viewer.app"

# Remove the bundle of a previous run so that no old file remains in it.
# 古いファイルが残らないように、前回のバンドルを削除する。
rm -rf "$APP" "$STAGE"

echo "== Build"
cmake --fresh -S "$ROOT/sources" -B "$BUILD_DIR" -G Ninja \
  -DQTDIR="$QT_ROOT_DIR" -DWITH_TRANSLATION=OFF
cmake --build "$BUILD_DIR"

echo "== Copy resources and Qt libraries"
cp -R "$ROOT/xdts_viewer_resources" "$APP/Contents/Resources/"
"$QT_ROOT_DIR/bin/macdeployqt" "$APP" -always-overwrite

# The official Qt binaries are universal. Keep only the arm64 code.
# Qt公式のバイナリはユニバーサル。arm64のコードだけを残す。
echo "== Remove Intel code"
mkdir -p "$STAGE"
ditto --arch arm64 "$APP" "$RELEASE_APP"

# The build leaves the path of the Qt directory in the executable. Remove it so
# that the app uses only the libraries in its bundle.
# ビルドした実行ファイルにはQtのフォルダのパスが残る。アプリがバンドル内の
# ライブラリだけを使うように削除する。
BIN="$RELEASE_APP/Contents/MacOS/xdts_viewer"
list_rpaths() {
  otool -l "$BIN" | sed -n 's/^ *path \(.*\) (offset [0-9]*)$/\1/p'
}
rpaths="$(list_rpaths)"
while IFS= read -r path; do
  case "$path" in
    /*) install_name_tool -delete_rpath "$path" "$BIN" ;;
  esac
done <<< "$rpaths"
if ! list_rpaths | grep -x '@executable_path/../Frameworks' >/dev/null; then
  install_name_tool -add_rpath '@executable_path/../Frameworks' "$BIN"
fi

# Every binary must be arm64 only, and must not depend on libraries which exist
# only on this Mac.
# すべてのバイナリがarm64のみで、このMacにしかないライブラリに依存していない
# ことを確認する。
echo "== Check the bundle"
failed=0
while IFS= read -r file; do
  file -b "$file" | grep 'Mach-O' >/dev/null || continue
  if [ "$(lipo -archs "$file")" != "arm64" ]; then
    echo "not arm64 only: $file"
    failed=1
  fi
  own_id="$(otool -D "$file" | sed -n '2p')"
  deps="$(otool -L "$file" |
    sed -n 's/^[[:space:]]\(.*\) (compatibility.*$/\1/p')"
  while IFS= read -r dep; do
    [ -n "$dep" ] && [ "$dep" != "$own_id" ] || continue
    case "$dep" in
      /usr/lib/* | /System/*) continue ;;
      @rpath/*) found="$RELEASE_APP/Contents/Frameworks/${dep#@rpath/}" ;;
      @executable_path/*) found="$(dirname "$BIN")/${dep#@executable_path/}" ;;
      @loader_path/*) found="$(dirname "$file")/${dep#@loader_path/}" ;;
      *) found="" ;;
    esac
    if [ -z "$found" ] || [ ! -e "$found" ]; then
      echo "library not in the bundle: $dep ($file)"
      failed=1
    fi
  done <<< "$deps"
done < <(find "$RELEASE_APP" -type f)
[ "$failed" = 0 ] || exit 1

# Apple Silicon does not run unsigned code. Sign ad-hoc (no certificate),
# from the inner items to the app itself.
# Apple Siliconは署名のないコードを実行できないため、内側の要素からアプリ本体の
# 順にad-hoc署名（証明書なし）を行う。
echo "== Sign"
find "$RELEASE_APP" -name .DS_Store -delete
xattr -cr "$RELEASE_APP"
find "$RELEASE_APP/Contents" -type f -name '*.dylib' \
  -exec codesign --force --sign - {} +
find "$RELEASE_APP/Contents/Frameworks" -maxdepth 1 -name '*.framework' \
  -exec codesign --force --sign - {} +
codesign --force --sign - "$RELEASE_APP"
codesign --verify --deep --strict "$RELEASE_APP"

echo "== Create dmg"
VERSION="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' \
  "$RELEASE_APP/Contents/Info.plist")"
DMG="$BUILD_DIR/XDTS_Viewer_${VERSION}_arm64.dmg"
ln -s /Applications "$STAGE/Applications"
hdiutil create -volname "XDTS Viewer $VERSION" -srcfolder "$STAGE" -ov \
  -format UDZO "$DMG"

echo "Created: $DMG"
