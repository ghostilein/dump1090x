#!/bin/sh
# Builds the RTL-SDR Blog driver with R82xx LNA/mixer/VGA access (the copy
# in mgrone/stream1090, thirdparty/rtl-sdr-blog, GPL v2+) as a static library
# under ./rtlsdr-blog, for: make RTLSDR_BLOG=yes
set -e
REPO=https://github.com/mgrone/stream1090.git
REV=${STREAM1090_REV:-cba1556dd39785ae8c09ef1c91a28144fb93e6f6}
DIR=$(pwd)/rtlsdr-blog
rm -rf "$DIR/src" "$DIR/build"
mkdir -p "$DIR"
git clone -q --filter=blob:none --no-checkout "$REPO" "$DIR/src"
git -C "$DIR/src" sparse-checkout set thirdparty/rtl-sdr-blog
git -C "$DIR/src" checkout -q "$REV"
cmake -S "$DIR/src/thirdparty/rtl-sdr-blog" -B "$DIR/build" \
      -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$DIR" \
      -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DDETACH_KERNEL_DRIVER=ON > "$DIR/cmake.log"
cmake --build "$DIR/build" --target rtlsdr_static -j"$(nproc)" > "$DIR/build.log"
mkdir -p "$DIR/lib" "$DIR/include"
cp "$DIR/build/src/librtlsdr.a" "$DIR/lib/"
cp "$DIR/src/thirdparty/rtl-sdr-blog/include/"*.h "$DIR/include/"
echo "built $DIR/lib/librtlsdr.a from stream1090 $REV"
echo "now: make RTLSDR_BLOG=yes"
