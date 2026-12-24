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
VolcaMos $version for macOS (Apple silicon and Intel, macOS 11 or newer)

1. Copy VolcaMos.vst3 to ~/Library/Audio/Plug-Ins/VST3
   and VolcaMos.component (Audio Unit) to ~/Library/Audio/Plug-Ins/Components
2. The plugin is not notarized. If macOS holds it back, open Terminal and run:
       xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/VolcaMos.vst3 ~/Library/Audio/Plug-Ins/Components/VolcaMos.component
3. Let your DAW scan for new plugins.
4. On the volca, turn on MIDI RX Short Message.

242 more sounds, shared by other owners on VolcaShare:
    python3 tools/found.py

How to set it up, and the source: https://github.com/MosrednA/VolcaMos
VolcaMos is free software under the AGPLv3. volca is a trademark of Korg, which has nothing to do with this project.
TXT
(cd "$root/build/package" && ditto -c -k --keepParent "$name" "$zip")
echo "$zip"
echo "SHA256    $(shasum -a 256 "$zip" | cut -d' ' -f1)"
