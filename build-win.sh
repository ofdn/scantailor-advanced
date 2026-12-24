#!/bin/sh
# Builds dist/ScanTailor-Advanced-1.2.1-openspeaks-beta4-windows.zip on a Mac.
# TOOLS holds llvm-mingw, Qt for Windows, the static libraries, and mutool and qpdf in pdf/, TESSDATA has ori_histv3.traineddata.
set -e
cd "$(dirname "$0")"
tools="${TOOLS:-$(cd ../win-build-tools && pwd)}"
tessdata="${TESSDATA:-$(brew --prefix)/share/tessdata}"
qt="$tools/qt/6.10.2/llvm-mingw_64"
out="$PWD/dist/ScanTailor-Advanced-1.2.1-openspeaks-beta4-windows"
export PATH="$tools/shim:$PATH"

cmake -G Ninja -B build-win -DCMAKE_TOOLCHAIN_FILE="$tools/mingw.cmake" -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTS=OFF -DPORTABLE_VERSION=ON -DQT_HOST_PATH="$tools/qt/6.10.2/macos" \
  -DBoost_INCLUDE_DIR="$tools/deps/include" -DBOOST_INCLUDEDIR="$tools/deps/include" \
  -DBoost_NO_BOOST_CMAKE=ON -DCMAKE_POLICY_DEFAULT_CMP0167=OLD
nice ninja -C build-win

rm -rf "$out"
mkdir -p "$out/translations" "$out/config" "$out/ocr/tessdata"
cp build-win/scantailor-advanced.exe "$out/"
cp build-win/*.qm "$out/translations/"
for dll in Core Gui Widgets Xml Network OpenGL OpenGLWidgets Svg; do
  cp "$qt/bin/Qt6$dll.dll" "$out/"
done
for plugin in platforms/qwindows styles/qmodernwindowsstyle imageformats/qjpeg imageformats/qsvg \
  imageformats/qico iconengines/qsvgicon tls/qschannelbackend; do
  mkdir -p "$out/$(dirname $plugin)"
  cp "$qt/plugins/$plugin.dll" "$out/$plugin.dll"
done
cp "$tools"/llvm/x86_64-w64-mingw32/bin/libc++.dll "$tools"/llvm/x86_64-w64-mingw32/bin/libunwind.dll "$out/"
cp "$tools/deps/bin/tesseract.exe" "$out/ocr/"
# mutool needs the Microsoft runtime, qpdf is the MinGW build
cp "$tools"/pdf/* "$out/ocr/"
cp "$tessdata/ori_histv3.traineddata" "$(brew --prefix)/share/tessdata/pdf.ttf" "$out/ocr/tessdata/"
cp LICENSE "$out/LICENSE.txt"
{ printf '\357\273\277'; sed 's/$/\r/' packaging/windows/README.txt; } > "$out/README.txt"
rm -f "$out/source.zip" "$out.zip"
git ls-files -co --exclude-standard | zip -q "$out/source.zip" -@
(cd dist && zip -q -r -X "$out.zip" "$(basename "$out")")
