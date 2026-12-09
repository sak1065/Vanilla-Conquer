#!/bin/bash
#
# Builds a Red Alert app for this Mac that runs on its own: a Release build with SDL3 and
# OpenAL (openal-soft) from Homebrew, with both libraries copied into the app.
#
# Usage: tools/macos/make_app.sh [--install]
#
#   The app is made in build-app/VanillaRA.app. With --install it is also copied to
#   ~/Applications, replacing an older copy there.
#
# Needs the Xcode command line tools, CMake, and Homebrew's sdl3 and openal-soft packages
# (brew install cmake ninja sdl3 openal-soft). The app finds the game data and settings in
# the same places as any other build. It is signed only for this Mac (ad hoc).
#
set -euo pipefail

INSTALL=no
for arg in "$@"; do
    case $arg in
    --install) INSTALL=yes ;;
    *)
        echo "usage: $0 [--install]" >&2
        exit 2
        ;;
    esac
done

SRC=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd -P)
WORK=$SRC/build-app
BUILD=$WORK/build
APP=$WORK/VanillaRA.app

SDL3_PREFIX=$(brew --prefix sdl3)
OPENAL_PREFIX=$(brew --prefix openal-soft)
if [ ! -d "$SDL3_PREFIX/lib" ] || [ ! -d "$OPENAL_PREFIX/lib" ]; then
    echo "Install Homebrew's sdl3 and openal-soft first: brew install sdl3 openal-soft" >&2
    exit 1
fi

GENERATOR=()
if command -v ninja > /dev/null; then
    GENERATOR=(-G Ninja)
fi

#
# Build. OpenAL is set explicitly, because CMake would otherwise pick Apple's old OpenAL
# framework.
#
echo "Building in $BUILD ..."
mkdir -p "$WORK"
cmake -S "$SRC" -B "$BUILD" ${GENERATOR[@]+"${GENERATOR[@]}"} -DCMAKE_BUILD_TYPE=Release \
    -DSDL3=ON -DSDL2=OFF -DBUILD_VANILLARA=ON -DBUILD_VANILLATD=OFF \
    -DBUILD_TESTS=OFF -DBUILD_TOOLS=OFF -DNETWORKING=ON -DOPENAL=ON \
    -DOPENAL_INCLUDE_DIR="$OPENAL_PREFIX/include/AL" \
    -DOPENAL_LIBRARY="$OPENAL_PREFIX/lib/libopenal.dylib" > "$WORK/configure.log" 2>&1 || {
    tail -20 "$WORK/configure.log" >&2
    echo "CMake failed; see $WORK/configure.log" >&2
    exit 1
}
cmake --build "$BUILD" --parallel > "$WORK/build.log" 2>&1 || {
    grep -E "error|FAILED" "$WORK/build.log" | head -20 >&2 || true
    echo "The build failed; see $WORK/build.log" >&2
    exit 1
}

rm -rf "$APP"
cp -Rp "$BUILD/vanillara.app" "$APP"
EXE=$APP/Contents/MacOS/vanillara

#
# Icon, made from the SVG in resources/ with the tools that come with macOS.
#
ICON=$WORK/icon
rm -rf "$ICON"
mkdir -p "$ICON/vanillara_icon.iconset"
qlmanage -t -s 1024 -o "$ICON" "$SRC/resources/vanillara_icon.svg" > /dev/null 2>&1 || true
if [ -f "$ICON/vanillara_icon.svg.png" ]; then
    for size in 16 32 128 256 512; do
        sips -z $size $size "$ICON/vanillara_icon.svg.png" \
            --out "$ICON/vanillara_icon.iconset/icon_${size}x${size}.png" > /dev/null
        sips -z $((size * 2)) $((size * 2)) "$ICON/vanillara_icon.svg.png" \
            --out "$ICON/vanillara_icon.iconset/icon_${size}x${size}@2x.png" > /dev/null
    done
    iconutil -c icns -o "$APP/Contents/Resources/vanillara_icon.icns" "$ICON/vanillara_icon.iconset"
else
    echo "warning: could not render the icon; the app gets the default icon" >&2
fi

#
# Copy every library that is not part of macOS into Contents/Frameworks, and make the game
# load it from there.
#
is_system_lib() {
    case $1 in
    /System/* | /usr/lib/*) return 0 ;;
    *) return 1 ;;
    esac
}

# Runs a command and shows its output only if it fails. (install_name_tool and codesign
# print warnings about the signatures that are expected here.)
quiet() {
    local out
    if ! out=$("$@" 2>&1); then
        echo "$out" >&2
        echo "Failed: $*" >&2
        return 1
    fi
}

FRAMEWORKS=$APP/Contents/Frameworks
mkdir -p "$FRAMEWORKS"
for lib in $(otool -L "$EXE" | awk 'NR > 1 { print $1 }'); do
    if is_system_lib "$lib"; then
        continue
    fi
    case $lib in
    /*) ;;
    *)
        echo "The game links $lib; this script copies only libraries with a full path" >&2
        exit 1
        ;;
    esac
    name=$(basename "$lib")
    cp -L "$lib" "$FRAMEWORKS/$name"
    chmod u+w "$FRAMEWORKS/$name"
    quiet install_name_tool -id "@executable_path/../Frameworks/$name" "$FRAMEWORKS/$name"
    quiet install_name_tool -change "$lib" "@executable_path/../Frameworks/$name" "$EXE"
done

#
# Remove the search paths (such as /opt/homebrew/lib) that the build added, so that the game
# cannot load libraries from outside the app through them.
#
for rpath in $(otool -l "$EXE" | awk '$1 == "cmd" && $2 == "LC_RPATH" { getline; getline; print $2 }'); do
    quiet install_name_tool -delete_rpath "$rpath" "$EXE"
done

# Check that none is left, in case otool printed them in a form the loop above did not read.
# (The output is stored first, so that a failing otool stops the script.)
load_commands=$(otool -l "$EXE")
case $load_commands in
*LC_RPATH*)
    echo "The game still has search paths (LC_RPATH) that this script could not remove" >&2
    exit 1
    ;;
esac

#
# The copied libraries must not need other libraries outside macOS.
#
for lib in "$FRAMEWORKS"/*.dylib; do
    for dep in $(otool -L "$lib" | awk 'NR > 1 { print $1 }'); do
        if ! is_system_lib "$dep" && [ "$dep" != "@executable_path/../Frameworks/$(basename "$lib")" ]; then
            echo "$(basename "$lib") needs $dep, which this script does not copy" >&2
            exit 1
        fi
    done
done

strip -Sx "$EXE"

#
# Changing the load paths breaks the signatures, so sign again (ad hoc, for this Mac).
#
quiet codesign --force -s - "$FRAMEWORKS"/*.dylib
quiet codesign --force -s - "$APP"
codesign --verify --deep --strict "$APP"

for dep in $(otool -L "$EXE" | awk 'NR > 1 { print $1 }'); do
    case $dep in
    @executable_path/../Frameworks/*) ;;
    *)
        if ! is_system_lib "$dep"; then
            echo "The game still loads $dep from outside the app" >&2
            exit 1
        fi
        ;;
    esac
done

echo "Made $APP"

if [ $INSTALL = yes ]; then
    if pgrep -x vanillara > /dev/null; then
        echo "The game is running; close it and run the script again to install." >&2
        exit 1
    fi
    mkdir -p "$HOME/Applications"
    rm -rf "$HOME/Applications/VanillaRA.app"
    ditto "$APP" "$HOME/Applications/VanillaRA.app"
    echo "Installed $HOME/Applications/VanillaRA.app"
fi
