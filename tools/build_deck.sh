#!/usr/bin/env bash
# Build the Steam Deck / Linux release tarball inside Valve's Steam Runtime 3
# "sniper" SDK (Debian 11, glibc 2.31), so it runs on any Linux with
# glibc 2.29 or newer, SteamOS included.
#
# Needs Docker (or Podman with a docker alias). The SDK's Python is 3.9 and
# the build wants 3.10+, so a Python 3.12 is built once inside the SDK and
# kept in <cache>/python (about 2 minutes the first time).
#
# usage: tools/build_deck.sh <rom> [output-dir]
set -euo pipefail

rom=$(readlink -f "$1")
out=$(readlink -m "${2:-$PWD/deck-build}")
src=$(cd "$(dirname "$0")/.." && pwd)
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
