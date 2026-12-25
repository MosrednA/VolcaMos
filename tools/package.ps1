# Makes build\VolcaMos-<version>-windows-x64.zip from the Release build, for a GitHub release.
$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..')
$plugin = Join-Path $root 'build\plugin\VolcaMos_artefacts\Release\VST3\VolcaMos.vst3'
$dll = Join-Path $plugin 'Contents\x86_64-win\VolcaMos.vst3'
if ([Text.Encoding]::Latin1.GetString([IO.File]::ReadAllBytes($dll)) -match 'MSVCP140|VCRUNTIME140') { throw 'This build needs the Visual C++ runtime. Configure again.' }
$version = [regex]::Match((Get-Content -Raw (Join-Path $root 'CMakeLists.txt')), 'project\(VolcaMos VERSION ([\d.]+)').Groups[1].Value
$name = "VolcaMos-$version-windows-x64"
$folder = Join-Path $root "build\package\$name"
$zip = Join-Path $root "build\$name.zip"
if (Test-Path $folder) { Remove-Item -Recurse -Force $folder }
New-Item -ItemType Directory -Force (Join-Path $folder 'tools'), (Join-Path $folder 'licences') | Out-Null
Copy-Item -Recurse $plugin $folder
Copy-Item (Join-Path $root 'tools\found.py'), (Join-Path $root 'tools\found.txt') (Join-Path $folder 'tools')
Copy-Item (Join-Path $root 'LICENSE') (Join-Path $folder 'licences\VolcaMos-AGPLv3.txt')
Copy-Item (Join-Path $root 'plugin\fonts\OFL-*.txt') (Join-Path $folder 'licences')
Set-Content (Join-Path $folder 'READ ME.txt') @"
VolcaMos $version for Windows (64-bit Windows 10 or 11)

Close your DAW first if you had an older version.

1. Copy the folder VolcaMos.vst3 to C:\Program Files\Common Files\VST3
2. Let your DAW scan for new plugins.
3. On the volca, turn on MIDI RX Short Message.

If Windows holds the plugin back: right-click the zip, Properties, Unblock, and unpack it again.

242 more sounds, shared by other owners on VolcaShare (needs Python 3.9 or newer; run it in this folder):
    python tools\found.py

Scenes are chosen with CC 102. Up to version 0.1.5 that was CC 20.

How to set it up in REAPER and Ableton Live, and the source: https://github.com/MosrednA/VolcaMos
VolcaMos is free software under the AGPLv3. volca is a trademark of Korg, which has nothing to do with this project.
"@
Compress-Archive -Path $folder -DestinationPath $zip -Force
"$zip"
"SHA256    $((Get-FileHash $zip).Hash)"
