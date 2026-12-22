#!/bin/sh
# Builds dist/ScanTailor Advanced.app and a zip of it. Needs:
#   brew install cmake ninja qtbase qtsvg qttools boost libtiff tesseract
# TESSDATA is the folder with ori_histv3.traineddata.
set -e
cd "$(dirname "$0")"
app="$PWD/dist/ScanTailor Advanced.app"
frameworks="$app/Contents/Frameworks"
tessdata="${TESSDATA:-$(brew --prefix)/share/tessdata}"

cmake -G Ninja -B build-mac -DCMAKE_BUILD_TYPE=Release -DPORTABLE_VERSION=OFF -DBUILD_TESTS=OFF \
  -DCMAKE_PREFIX_PATH="$(brew --prefix)"
nice ninja -C build-mac

rm -rf "$app"
mkdir -p dist
cp -R build-mac/scantailor-advanced.app "$app"
mkdir -p "$app/Contents/Resources/translations"
cp build-mac/*.qm "$app/Contents/Resources/translations/"
cp LICENSE "$app/Contents/Resources/"
mkdir -p "$app/Contents/Resources/tessdata"
cp "$tessdata/ori_histv3.traineddata" "$(brew --prefix)/share/tessdata/pdf.ttf" "$app/Contents/Resources/tessdata/"
cp -L "$(brew --prefix)/bin/tesseract" "$app/Contents/MacOS/"
chmod u+w "$app/Contents/MacOS/tesseract"

# its signature check fails until the libraries are signed again below
macdeployqt "$app" -executable="$app/Contents/MacOS/tesseract" -verbose=0 || true

# macdeployqt leaves some Homebrew paths behind
for lib in "$frameworks"/*.dylib; do
  install_name_tool -id "@rpath/$(basename "$lib")" "$lib" 2>/dev/null
  otool -L "$lib" | awk '/^\t\/opt\/homebrew|^\t\/usr\/local/ {print $1}' | while read -r old; do
    install_name_tool -change "$old" "@executable_path/../Frameworks/$(basename "$old")" "$lib" 2>/dev/null
  done
done
for program in scantailor-advanced tesseract; do
  file="$app/Contents/MacOS/$program"
  install_name_tool -delete_rpath "$(brew --prefix)/lib" "$file" 2>/dev/null || true
  otool -l "$file" | grep -q "@executable_path/../Frameworks " ||
    install_name_tool -add_rpath "@executable_path/../Frameworks" "$file" 2>/dev/null
done
codesign --force --deep -s - "$app"
codesign --verify --deep --strict "$app"
rm -f dist/ScanTailor-Advanced-1.2.1-openspeaks-beta2-mac.zip
ditto -c -k --keepParent "$app" dist/ScanTailor-Advanced-1.2.1-openspeaks-beta2-mac.zip
