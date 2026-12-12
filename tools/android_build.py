"""Build the BattleTech Recomp Android APK.

    python tools/android_build.py --rom <rom> --build-dir <dir> --android-sdk <sdk>
    ... --signing <file>    a signed release APK (see README, Android)

Calls the engine's build_android.py like build_title.py --platform android does,
but without its refusal of build folders on C:. build_android.ps1 uses this.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys

TITLE = Path(__file__).resolve().parent.parent
ENGINE = TITLE / 'segagenesisrecomp'


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--rom', required=True, type=Path)
    ap.add_argument('--build-dir', required=True, type=Path)
    ap.add_argument('--android-sdk', type=Path)
    ap.add_argument('--android-abi', choices=('arm64-v8a', 'armeabi-v7a', 'x86_64'), default='arm64-v8a')
    ap.add_argument('--profile', choices=('quick', 'review', 'release'), default='quick')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 3)
    ap.add_argument('--cache-dir', type=Path)
    ap.add_argument('--signing', type=Path, help='signing .properties file; builds a signed release APK')
    args = ap.parse_args()
    if args.signing:
        signing = args.signing.resolve(strict=True)
        if TITLE in signing.parents:
            sys.exit('Keep the signing file and keystore outside the project folder.')
        os.environ['GENESIS_SIGNING_PROPERTIES'] = str(signing)
        args.profile = 'release'
    elif args.profile == 'release':
        sys.exit('A release APK needs --signing, or it is left unsigned and won\'t install.')
    rom = args.rom.resolve(strict=True)
    build = args.build_dir.resolve()
    build.mkdir(parents=True, exist_ok=True)
    cache = (args.cache_dir or TITLE / 'build' / 'engine-cache').resolve()
    cache.mkdir(parents=True, exist_ok=True)
    scratch = build / 'tmp'
    scratch.mkdir(exist_ok=True)
    for key in ('TEMP', 'TMP', 'TMPDIR'):
        os.environ[key] = str(scratch)
    os.environ['PYTHONDONTWRITEBYTECODE'] = '1'
    os.environ['XDG_CACHE_HOME'] = str(cache)
    os.environ['CCACHE_DIR'] = str(cache / 'ccache')
    os.environ['CCACHE_BASEDIR'] = str(TITLE)
    # The values build_title.py would pass for this title.
    args.engine = None
    args.target = ['BattleTechRecomp']
    args.execution = 'hle'
    args.android_mode = 'sonic3k'  # unused by single-cartridge titles
    # Gradle compiles the engine's Java before CMake configures, and CMake is
    # where lib-patches/ are normally applied, so apply them now.
    cmake = shutil.which('cmake')
    if not cmake:
        sys.exit('CMake is required')
    subprocess.run([cmake, '-P', str(TITLE / 'cmake/ApplyLibPatchesScript.cmake')], check=True)
    sys.path.insert(0, str(ENGINE / 'tools'))
    from build_android import build_android
    build_android(args, TITLE, build, cache, [rom])
    # Gradle names it after the engine's project; copy it to a proper name.
    apks = sorted((build / 'gradle').rglob('*.apk'), key=lambda p: p.stat().st_mtime)
    if not apks:
        sys.exit('The build finished but no APK was found.')
    arch = {'arm64-v8a': 'arm64', 'armeabi-v7a': 'arm32', 'x86_64': 'x86_64'}[args.android_abi]
    out = build / f'BattleTechRecomp-android-{arch}.apk'
    shutil.copyfile(apks[-1], out)
    print('APK:', out)


if __name__ == '__main__':
    main()
