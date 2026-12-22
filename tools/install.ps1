# Copies the built plugin to the user's VST3 folder and checks that the installed file is the new one.
# A DAW that has the plugin loaded keeps the old file until it restarts: Windows lets a loaded file be moved
# away, not overwritten.
$ErrorActionPreference = 'Stop'
$from = Join-Path $PSScriptRoot '..\build\plugin\VolcaMos_artefacts\Release\VST3\VolcaMos.vst3'
$to = Join-Path $env:LOCALAPPDATA 'Programs\Common\VST3'
$dll = 'Contents\x86_64-win\VolcaMos.vst3'
$installed = Join-Path $to "VolcaMos.vst3\$dll"
if (Test-Path $installed) { Move-Item $installed (Join-Path $env:TEMP "VolcaMos-$([guid]::NewGuid()).old") }
Copy-Item -Recurse -Force $from $to
$new = Get-FileHash (Join-Path $from $dll)
$there = Get-FileHash $installed
if ($new.Hash -ne $there.Hash) { throw "The installed file is not the new one: $installed" }
"Installed $installed"
"SHA256    $($there.Hash)"
Get-Process | Where-Object { $_.Modules.FileName -like '*VolcaMos*' } | ForEach-Object { "$($_.Name) still runs the old one; it takes the new one after a restart." }
