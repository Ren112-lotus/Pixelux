param([switch]$TestVulkan, [switch]$Play, [switch]$Gallery, [switch]$UI, [switch]$Showcase, [string]$Jobs='8',
    [Alias('Help','-help')][switch]$HelpText,
    [Alias('help-json','-help-json')][switch]$HelpJson
)
$ErrorActionPreference='Stop'
if($HelpText -or $HelpJson -or $Jobs -in '--help','--help-json') {
    Import-Module (Join-Path $PSScriptRoot 'CliHelp.psm1')
    Write-PixeluxHelp $MyInvocation.MyCommand 'Build Pixelux and run CTest. Optionally launch a demo.' ($HelpJson -or $Jobs -eq '--help-json')
    return
}
if($Jobs -notmatch '^[0-9]+$' -or [int]$Jobs -notin 1..256) {throw 'Jobs must be between 1 and 256'}
$root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$build=Join-Path $root 'build/game'
$gpu=if ($TestVulkan) { "ON" } else { "OFF" }
cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DPIXELUX_TEST_VULKAN=$gpu" -DPIXELUX_INSTALL=ON
if ($LASTEXITCODE) { throw "CMake configuration failed" }
cmake --build "$build" --parallel $Jobs
if ($LASTEXITCODE) { throw "Compilation failed" }
ctest --test-dir "$build" --output-on-failure
if ($LASTEXITCODE) { throw "Test failed" }
if ($Showcase) { & (Join-Path $build 'PixeluxShowcase.exe') }
elseif ($UI) { & (Join-Path $build 'PixeluxUI.exe') }
elseif ($Gallery) { & (Join-Path $build 'PixeluxGallery.exe') }
elseif ($Play) { & (Join-Path $build 'LumenLake.exe') }
