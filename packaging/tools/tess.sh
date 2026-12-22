#!/bin/sh
# static leptonica and tesseract.exe for Windows, after deps.sh
set -e
cd "$(dirname "$0")"
b() { name=$1; shift; cmake -G Ninja -S src/$name -B obj/$name -DCMAKE_TOOLCHAIN_FILE="$PWD/mingw.cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/deps" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_SHARED_LIBS=OFF -DSW_BUILD=OFF "$@" && nice ninja -j 4 -C obj/$name install; }
b lept -DENABLE_GIF=OFF -DENABLE_WEBP=OFF -DENABLE_OPENJPEG=OFF -DBUILD_PROG=OFF
grep -q "find_package(ZLIB" deps/lib/cmake/leptonica/LeptonicaConfig.cmake ||
  sed -i '' '1s/^/find_package(ZLIB)\nfind_package(JPEG)\n/' deps/lib/cmake/leptonica/LeptonicaConfig.cmake
# lets tesseract.exe open files with names in any script
echo '1 24 "utf8.manifest"' > utf8.rc
llvm/bin/x86_64-w64-mingw32-windres utf8.rc -o utf8.o
b tess -DBUILD_TRAINING_TOOLS=OFF -DDISABLE_CURL=ON -DDISABLE_ARCHIVE=ON -DOPENMP_BUILD=OFF -DENABLE_NATIVE=OFF \
  -DLeptonica_DIR="$PWD/deps/lib/cmake/leptonica" -DCMAKE_CXX_FLAGS=-D_USE_MATH_DEFINES -DCMAKE_EXE_LINKER_FLAGS="-static $PWD/utf8.o"
