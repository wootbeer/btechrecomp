#!/usr/bin/env bash
# usage: tools/package_linux.sh <build-dir> <output.tar.gz>
#
# Packs a release build into a Linux / Steam Deck tarball. Run it inside the
# Steam Runtime "sniper" SDK container on a build made there (tools/build_deck.sh
# does both). Bundles every library except those that must come from the
# player's system: glibc, GPU drivers and their loaders (GL, EGL, drm, gbm,
# vulkan), and libs tied to system daemons and config (wayland, asound, X11/xcb,
# dbus, systemd, udev). libstdc++ is linked statically so it can't clash with the
# newer one a GPU driver loads.
set -euo pipefail

if [ $# -ne 2 ]; then
    echo "usage: $0 <build-dir> <output.tar.gz>" >&2
    exit 2
fi
build=$(cd "$1" && pwd)
output=$2
here=$(cd "$(dirname "$0")/.." && pwd)
name=BattleTechRecomp
stage=$(mktemp -d)/$name
trap 'rm -rf "$(dirname "$stage")"' EXIT
mkdir -p "$stage/lib" "$stage/licenses/libraries"

cp -a "$build/bin/$name" "$build/bin/assets" "$build/bin/docs" "$stage/"
[ -d "$build/bin/tools" ] && cp -a "$build/bin/tools" "$stage/"
cp "$here/README.md" "$stage/README.md"
cp "$here/CHANGELOG.md" "$stage/CHANGELOG.md"
mkdir -p "$stage/docs/btech"
cp "$here"/docs/*.md "$stage/docs/btech/"
strip --strip-unneeded "$stage/$name"

# Libraries the system must provide (sonames, as regular expressions).
system_lib='^(ld-linux.*|libc|libm|libdl|libpthread|librt|libresolv|libutil|libanl|libnsl|libcrypt|libmvec)\.so|^lib(GL|GLX|GLdispatch|OpenGL|EGL|GLESv[12].*|drm|gbm|vulkan|wayland-client|wayland-egl|wayland-cursor|wayland-server|asound|X11|X11-xcb|xcb.*|dbus-1|systemd|udev)\.so'

bundle_one() {   # soname path
    local soname=$1 path=$2 pkg=
    [[ $soname =~ $system_lib ]] && return 0
    [ -e "$stage/lib/$soname" ] && return 0
    cp -L "$path" "$stage/lib/$soname"
    # Its licence is the owning Debian package's copyright file.
    pkg=$(dpkg -S "$(readlink -f "$path")" 2>/dev/null | cut -d: -f1 | sed -n 1p) || true
    [ -z "$pkg" ] && { pkg=$(dpkg -S "$path" 2>/dev/null | cut -d: -f1 | sed -n 1p) || true; }
    if [ -n "$pkg" ] && [ -f "/usr/share/doc/$pkg/copyright" ]; then
        cp "/usr/share/doc/$pkg/copyright" "$stage/licenses/libraries/$pkg.txt"
    else
        echo "warning: no licence found for $soname ($path)" >&2
    fi
}

# Bundle everything ldd says a file loads.
bundle_closure() {
    local soname path
    while read -r soname path; do
        bundle_one "$soname" "$path"
    done < <(ldd "$1" | awk '/=> \//{print $1" "$3}')
}

bundle_closure "$stage/$name"
# dlopen'd at run time, so ldd misses them: SDL3 (loaded by sdl2-compat),
# libdecor (Wayland window decorations) and libsamplerate.
for soname in libSDL3.so.0 libdecor-0.so.0 libsamplerate.so.0; do
    path=$(ldconfig -p | awk -v s="$soname" '$1==s && /x86-64/ && !f {print $NF; f=1}')
    if [ -z "$path" ]; then
        echo "warning: $soname not found on the build machine" >&2
        continue
    fi
    bundle_one "$soname" "$path"
    bundle_closure "$path"
done

# Licences of the program's own parts.
eng=$here/segagenesisrecomp
cp "$here/LICENSE.md" "$stage/licenses/btechrecomp.txt"
cp "$eng/LICENSE.md" "$stage/licenses/segagenesisrecomp.txt"
cp "$here/recomp-ui/LICENSE" "$stage/licenses/recomp-ui.txt"
cp "$here/recomp-ui/src/third_party/imgui/LICENSE.txt" "$stage/licenses/Dear-ImGui.txt"
for d in m68k-recomp-core z80-recomp-core rbengine; do
    cp "$eng/external/$d/LICENSE" "$stage/licenses/$d.txt"
done
for f in clowncommon/LICENCE.txt minicoro/LICENSE superzazu/LICENSE xxhash/LICENSE.txt ymfm/LICENSE; do
    cp "$eng/runner/external/$f" "$stage/licenses/$(dirname "$f").txt"
done
cp "$eng/tools/release/licenses/GCC-Runtime-Exception-3.1.txt" "$stage/licenses/"
cp "$eng/tools/release/licenses/GCC-GPL-3.0.txt" "$stage/licenses/"

cat > "$stage/run.sh" <<'EOF'
#!/bin/sh
# Starts the game with its bundled libraries. Add this file to Steam
# (System > Add to Steam in the game's Esc menu does it for you).
HERE=$(dirname "$(readlink -f "$0")")
export LD_LIBRARY_PATH="$HERE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$HERE/BattleTechRecomp" "$@"
EOF
chmod +x "$stage/run.sh" "$stage/$name"

# Show the newest glibc version needed, to check against the glibc 2.29 target.
need=$(objdump -T "$stage/$name" "$stage"/lib/*.so* | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)
echo "highest glibc symbol: $need"

tar -C "$(dirname "$stage")" -czf "$output" "$name"
echo "wrote $output"
