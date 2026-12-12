#!/usr/bin/env bash
# usage: tools/build_deck.sh <rom> [output-dir]
#
# Builds the Linux / Steam Deck release tarball inside Valve's Steam Runtime 3
# "sniper" SDK (glibc 2.31), so it runs on SteamOS and any Linux with glibc 2.29+.
# Needs Docker. The SDK's Python is 3.9 and the build needs 3.10+, so Python 3.12
# is built once into <output-dir>/cache/python (about 2 minutes).
set -euo pipefail

if [ $# -lt 1 ] || [ ! -f "$1" ]; then
    echo "usage: $0 <rom> [output-dir]" >&2
    exit 2
fi
rom=$(readlink -f "$1")
src=$(cd "$(dirname "$0")/.." && pwd)
out=$(readlink -m "${2:-$src/build/deck}")
image=registry.gitlab.steamos.cloud/steamrt/sniper/sdk:latest
cache=$out/cache
mkdir -p "$out/build" "$cache"

docker pull -q "$image" >/dev/null

if [ ! -x "$cache/python/bin/python3" ]; then
    ver=3.12.8
    tgz=$cache/Python-$ver.tgz
    [ -f "$tgz" ] || curl -fsSL -o "$tgz" "https://www.python.org/ftp/python/$ver/Python-$ver.tgz"
    echo "5978435c479a376648cb02854df3b892ace9ed7d32b1fead652712bee9d03a45  $tgz" | sha256sum -c -
    docker run --rm -v "$cache:/cache" "$image" bash -c "
        set -e; cd /tmp && tar -xzf /cache/Python-$ver.tgz && cd Python-$ver &&
        ./configure --prefix=/cache/python --without-ensurepip >/dev/null &&
        make -j\$(nproc) >/dev/null && make install >/dev/null"
fi

docker run --rm --network host \
    -v "$src:/src" -v "$out:/out" -v "$rom:/rom.bin:ro" \
    -e PATH=/out/cache/python/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
    -e CC=gcc-14 -e CXX=g++-14 \
    "$image" bash -c "
        set -e
        git config --global --add safe.directory '*'
        cd /src
        python3 segagenesisrecomp/tools/build_title.py --title . --rom /rom.bin \
            --build-dir /out/build --profile release
        tools/package_linux.sh /out/build /out/BattleTechRecomp-linux-x86_64.tar.gz"
echo "Done: $out/BattleTechRecomp-linux-x86_64.tar.gz"
