#!/usr/bin/env bash
# Packs the built plugin of one platform into the files a GitHub release carries.
# Usage: tools/package_release.sh <windows|linux|macos> <artefacts dir> <out dir>
#   artefacts dir: where JUCE put the formats (build/GRMGuitar_artefacts/Release)
set -euo pipefail

platform="$1"
artefacts="$2"
out="$3"
name="GRM Guitar"
prefix="GRM-Guitar-${platform}"

mkdir -p "$out"
out="$(cd "$out" && pwd)"

# zips one bundle or file, keeping its name (and its executable bit on Linux and macOS)
pack() {
    local dir="$1" item="$2" archive="$3"
    if [ "$platform" = "windows" ]; then
        (cd "$dir" && 7z a -tzip -bso0 "$out/$archive" "$item")
    elif [ "$platform" = "macos" ]; then
        ditto -c -k --keepParent "$dir/$item" "$out/$archive"
    else
        (cd "$dir" && zip -qry "$out/$archive" "$item")
    fi
}

case "$platform" in
    windows)
        pack "$artefacts/VST3" "$name.vst3" "$prefix-vst3.zip"
        pack "$artefacts/CLAP" "$name.clap" "$prefix-clap.zip"
        cp "$artefacts/Standalone/$name.exe" "$out/$prefix-standalone.exe"
        ;;
    linux)
        pack "$artefacts/VST3" "$name.vst3" "$prefix-vst3.zip"
        pack "$artefacts/LV2" "$name.lv2" "$prefix-lv2.zip"
        pack "$artefacts/CLAP" "$name.clap" "$prefix-clap.zip"
        pack "$artefacts/Standalone" "$name" "$prefix-standalone.zip"
        ;;
    macos)
        # not notarized: an ad hoc signature lets Apple silicon load it once the quarantine is lifted
        for bundle in "$artefacts/VST3/$name.vst3" "$artefacts/AU/$name.component" "$artefacts/CLAP/$name.clap" "$artefacts/Standalone/$name.app"; do
            codesign --force --deep --sign - "$bundle"
        done
        pack "$artefacts/VST3" "$name.vst3" "$prefix-vst3.zip"
        pack "$artefacts/AU" "$name.component" "$prefix-au.zip"
        pack "$artefacts/CLAP" "$name.clap" "$prefix-clap.zip"
        pack "$artefacts/Standalone" "$name.app" "$prefix-standalone.zip"
        ;;
    *)
        echo "unknown platform: $platform" >&2
        exit 1
        ;;
esac

ls -l "$out"