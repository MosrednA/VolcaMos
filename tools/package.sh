#!/bin/bash
# macOS: makes build/VolcaMos-<version>-macos.zip from the Release build, for a GitHub release.
# The bundles are signed ad hoc, not notarized: the READ ME says how to let them load.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
artefacts="$root/build/plugin/VolcaMos_artefacts/Release"
version="$(sed -nE 's/^project\(VolcaMos VERSION ([0-9.]+).*/\1/p' "$root/CMakeLists.txt")"
name="VolcaMos-$version-macos"
folder="$root/build/package/$name"
zip="$root/build/$name.zip"

for arch in arm64 x86_64; do
    lipo "$artefacts/VST3/VolcaMos.vst3/Contents/MacOS/VolcaMos" -verify_arch "$arch" \
        || { echo "The build has no $arch. Configure again with CMAKE_OSX_ARCHITECTURES=\"arm64;x86_64\"." >&2; exit 1; }
done

rm -rf "$folder" "$zip"
mkdir -p "$folder/tools" "$folder/licences"
cp -R "$artefacts/VST3/VolcaMos.vst3" "$folder/"
[ -d "$artefacts/AU/VolcaMos.component" ] && cp -R "$artefacts/AU/VolcaMos.component" "$folder/"
for b in "$folder"/*.vst3 "$folder"/*.component; do [ -e "$b" ] && codesign --force --deep -s - "$b"; done
cp "$root/tools/found.py" "$root/tools/found.txt" "$folder/tools/"
cp "$root/LICENSE" "$folder/licences/VolcaMos-AGPLv3.txt"
cp "$root"/plugin/fonts/OFL-*.txt "$folder/licences/"
cat > "$folder/READ ME.txt" <<TXT
VolcaMos $version for macOS, beta (Apple silicon and Intel, macOS 11 or newer)

Close your DAW first if you had an older version.

1. In Finder, choose Go > Go to Folder and enter ~/Library/Audio/Plug-Ins
2. Copy VolcaMos.vst3 to the folder VST3 in there. Make that folder if it does not exist.
3. The plugin is not notarized by Apple, so macOS holds it back. Open Terminal and run:
       xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/VolcaMos.vst3
4. Let your DAW scan for new plugins.
5. On the volca, turn on MIDI RX Short Message.

Use the VST3, in REAPER or Ableton Live. VolcaMos.component is the same plugin as an Audio Unit; it
goes in the folder Components and needs the same command:
       xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/VolcaMos.component
Logic does not pass an Audio Unit's MIDI on to a hardware output, so it cannot drive a volca.

242 more sounds, shared by other owners on VolcaShare (needs Python 3.9 or newer; run it in this folder):
    python3 tools/found.py

Scenes are chosen with CC 102. Up to version 0.1.5 that was CC 20.

This version is new and has been used far less than the one for Windows. If something is wrong:
https://github.com/MosrednA/VolcaMos/issues

How to set it up in REAPER and Ableton Live, and the source: https://github.com/MosrednA/VolcaMos
VolcaMos is free software under the AGPLv3. volca is a trademark of Korg, which has nothing to do with this project.
TXT
(cd "$root/build/package" && ditto -c -k --keepParent "$name" "$zip")
echo "$zip"
echo "SHA256    $(shasum -a 256 "$zip" | cut -d' ' -f1)"
