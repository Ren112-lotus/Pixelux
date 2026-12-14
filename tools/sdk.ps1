#requires -Version 7.2
param([string]$Build='build/game')
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$bin=[IO.Path]::GetFullPath($Build,$root)
$cache=Get-Content -LiteralPath (Join-Path $bin CMakeCache.txt) -Raw
if($cache -notmatch '(?m)^PIXELUX_INSTALL:BOOL=ON\s*$') { throw 'Configure with PIXELUX_INSTALL=ON first.' }
if($cache -notmatch '(?m)^CMAKE_CXX_COMPILER:FILEPATH=.*(g\+\+|c\+\+)(\.exe)?\s*$' -or
   $cache -notmatch '(?m)^CMAKE_BUILD_TYPE:STRING=Release\s*$' -or
   !(Test-Path -LiteralPath (Join-Path $bin 'libpixelux.a'))) {
    throw 'This script packages the MinGW static SDK. Use cmake --install for other toolchains.'
}
$stage=Join-Path $bin ('sdk-'+[guid]::NewGuid().ToString('N')+'/PixeluxSDK')
cmake --install "$bin" --prefix "$stage" --config Release
if($LASTEXITCODE){throw 'Installing Pixelux SDK failed'}
$dist=Join-Path $root 'dist'
New-Item -ItemType Directory -Path $dist -Force | Out-Null
$target=Join-Path $dist 'Pixelux-SDK-MinGW-x64.zip'
$temp="$target.$([guid]::NewGuid().ToString('N')).tmp"
[IO.Compression.ZipFile]::CreateFromDirectory($stage,$temp,[IO.Compression.CompressionLevel]::Optimal,$true,[Text.Encoding]::UTF8)
[IO.File]::Move($temp,$target,$true)
Get-Item -LiteralPath $target | Select-Object FullName,Length
