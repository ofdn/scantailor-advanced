#!/bin/sh
# static zlib, png, jpeg and tiff for Windows, into deps/
set -e
cd "$(dirname "$0")"
b() { name=$1; shift; cmake -G Ninja -S src/$name -B obj/$name -DCMAKE_TOOLCHAIN_FILE="$PWD/mingw.cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/deps" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 "$@" && nice ninja -C obj/$name install; }
b zlib -DZLIB_BUILD_SHARED=OFF -DZLIB_BUILD_TESTING=OFF
cp deps/lib/libzs.a deps/lib/libz.a
b png -DPNG_SHARED=OFF -DPNG_TESTS=OFF -DPNG_TOOLS=OFF &
png=$!
b jpeg -DENABLE_SHARED=OFF -DWITH_SIMD=OFF -DWITH_TURBOJPEG=OFF
wait $png
b tiff -DBUILD_SHARED_LIBS=OFF -Dtiff-tools=OFF -Dtiff-tests=OFF -Dtiff-contrib=OFF -Dtiff-docs=OFF -Dlzma=OFF -Dzstd=OFF -Dwebp=OFF -Djbig=OFF -Dlerc=OFF -Dlibdeflate=OFF
