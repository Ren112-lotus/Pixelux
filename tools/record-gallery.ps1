# PowerShell 7.4+ preserves native binary pipeline data.
#Requires -Version 7.4
param([string]$Build='build/game',
    [Alias('Help','-help')][switch]$HelpText,
    [Alias('help-json','-help-json')][switch]$HelpJson
)
$ErrorActionPreference='Stop'
if($HelpText -or $HelpJson -or $Build -in '--help','--help-json') {
    Import-Module (Join-Path $PSScriptRoot 'CliHelp.psm1')
    Write-PixeluxHelp $MyInvocation.MyCommand 'Render the gallery tour to video with FFmpeg.' ($HelpJson -or $Build -eq '--help-json')
    return
}
$root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$tool=Join-Path $root "$Build/pixelux_gallery_reel.exe"
$output=Join-Path $root 'docs/PixeluxGallery.mp4'
cmake --build (Join-Path $root $Build) --target pixelux_gallery_reel --parallel
if($LASTEXITCODE){throw 'Build failed'}
& $tool --rgba | ffmpeg -loglevel error -y -f rawvideo -pixel_format rgba -video_size 1440x810 -framerate 30 -i pipe:0 -an -c:v libx264 -preset medium -crf 15 -pix_fmt yuv420p -movflags +faststart "$output"
if($LASTEXITCODE){throw 'Recording failed'}
$frames=ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$output"
if($LASTEXITCODE -or [int]$frames -ne 1710){throw "Expected 1710 frames, got $frames"}
Write-Output "Saved $output"
