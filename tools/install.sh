#!/bin/bash
# macOS: copies the built VST3 and AU to the user's plug-in folders, signs them ad hoc so they load on
# Apple silicon, and checks that the installed binary is the new one. A DAW that has the plugin loaded
# keeps running the old one until it restarts.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
artefacts="$root/build/plugin/VolcaMos_artefacts/Release"
plugins="$HOME/Library/Audio/Plug-Ins"

install_one() { # bundle, destination folder
    local from="$artefacts/$1" to="$plugins/$2"
    [ -d "$from" ] || { echo "Not built: $from" >&2; exit 1; }
    mkdir -p "$to"
    rm -rf "$to/$(basename "$1")"
    cp -R "$from" "$to/"
    local name new there
    name="$(basename "$1")"
    new="$(shasum -a 256 "$from/Contents/MacOS/VolcaMos" | cut -d' ' -f1)"
    there="$(shasum -a 256 "$to/$name/Contents/MacOS/VolcaMos" | cut -d' ' -f1)"
    [ "$new" = "$there" ] || { echo "The installed file is not the new one: $to/$name" >&2; exit 1; }
    codesign --force --deep -s - "$to/$name" 2>/dev/null # after the check: signing rewrites the binary
    xattr -dr com.apple.quarantine "$to/$name" 2>/dev/null || true
    echo "Installed $to/$name"
}

install_one VST3/VolcaMos.vst3 VST3
if [ -d "$artefacts/AU/VolcaMos.component" ]; then
    install_one AU/VolcaMos.component Components
    killall -9 AudioComponentRegistrar 2>/dev/null || true # so Logic and auval see the new AU
fi
pgrep -fl 'Live|REAPER|Logic' >/dev/null && echo "A DAW is running; it takes the new plugin after a restart." || true
