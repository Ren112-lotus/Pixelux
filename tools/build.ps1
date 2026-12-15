param([switch]$TestVulkan, [switch]$Play, [switch]$Gallery, [switch]$UI, [switch]$Showcase, [ValidateRange(1,256)][int]$Jobs=8)
$ErrorActionPreference='Stop'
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
