#requires -Version 7.2
# Measure a real edit -> linked executable -> one hidden frame, without touching
# the working tree or another build's timestamps. The snapshot is kept for inspection.
param(
    [string]$Game='../Shiranagi',
    [ValidateRange(1,64)][int]$Jobs=6,
    [ValidateRange(1,25)][int]$Runs=3,
    [switch]$Pch,
    [string]$Cache='',
    [string]$Label='local',
    [Alias('Help','-help')][switch]$HelpText,
    [Alias('help-json','-help-json')][switch]$HelpJson
)
$ErrorActionPreference='Stop'
if($HelpText -or $HelpJson -or $Game -in '--help','--help-json') {
    Import-Module (Join-Path $PSScriptRoot 'CliHelp.psm1')
    Write-PixeluxHelp $MyInvocation.MyCommand 'Measure incremental Shiranagi builds and one-frame launches in an isolated copy.' ($HelpJson -or $Game -eq '--help-json')
    return
}
$engine=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$source=[IO.Path]::GetFullPath($Game,$engine)
$work=Join-Path $engine ('build/measure-'+[guid]::NewGuid().ToString('N').Substring(0,8))
$copy=Join-Path $work 'Shiranagi'
$sdk=Join-Path $work 'Pixelux'
$build=Join-Path $work 'bin'
New-Item -ItemType Directory -Path $copy,$sdk,(Join-Path $copy 'art') -Force | Out-Null
Write-Host "Snapshot $work"
foreach($item in 'CMakeLists.txt','cmake','include','src','shaders') {
    Copy-Item -LiteralPath (Join-Path $engine $item) -Destination $sdk -Recurse
}
foreach($item in 'CMakeLists.txt','src','tools','Assets','se','tests') {
    Copy-Item -LiteralPath (Join-Path $source $item) -Destination $copy -Recurse
}
foreach($item in 'game.rc','shiranagi.ico','cels','sterile-liminality.mp3') {
    Copy-Item -LiteralPath (Join-Path $source "art/$item") -Destination (Join-Path $copy 'art') -Recurse
}
Get-ChildItem -LiteralPath (Join-Path $source 'art') -File -Filter '*.inc' |
    Copy-Item -Destination (Join-Path $copy 'art')
$archives=if(Test-Path -LiteralPath (Join-Path $engine 'vendor')){'vendor'}else{'build/deps'}
$opts=@('-G','Ninja','-DCMAKE_BUILD_TYPE=Release','-DBUILD_TESTING=OFF',
    "-DPIXELUX_ARCHIVE_DIR=$(Join-Path $engine $archives)",
    "-DPIXELUX_USE_PCH=$($Pch.IsPresent)","-DPIXELUX_COMPILER_CACHE=$Cache")
cmake -S $copy -B $build @opts
if($LASTEXITCODE){throw 'Cannot configure the benchmark'}
function Build-ShiranagiSample {
    cmake --build $build --target Shiranagi --parallel $Jobs
    if($LASTEXITCODE){throw 'Sample build failed'}
}
Build-ShiranagiSample
$program=Join-Path $build 'Shiranagi.exe'
$png=Join-Path $work 'startup.png'
function Invoke-StartupSample {
    & $program --frames 1 --capture $png | Out-Host
    if($LASTEXITCODE -or !(Test-Path -LiteralPath $png)){throw 'One-frame launch failed'}
}
Invoke-StartupSample
$rows=foreach($iteration in 1..$Runs) {
    foreach($item in 'fighter.cpp','stage.hpp') {
        $file=Join-Path $copy "src/$item"
        [IO.File]::AppendAllText($file,"`n// build measurement $iteration`n")
        $watch=[Diagnostics.Stopwatch]::StartNew()
        Build-ShiranagiSample | Out-Host
        $compile=$watch.Elapsed.TotalSeconds
        Invoke-StartupSample
        $total=$watch.Elapsed.TotalSeconds
        [pscustomobject]@{file=$item; run=$iteration; buildSeconds=$compile; launchSeconds=$total-$compile; totalSeconds=$total}
    }
}
$report=[ordered]@{label=$Label; pch=$Pch.IsPresent; cache=$Cache; jobs=$Jobs; bytes=(Get-Item $program).Length; samples=$rows}
$report | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $work 'measure.json') -Encoding utf8NoBOM
$rows | Format-Table
Write-Host "Report $work/measure.json"
