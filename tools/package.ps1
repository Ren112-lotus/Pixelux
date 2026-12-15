param([string]$Build="build/game")
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$bin=[IO.Path]::GetFullPath($Build,$root)
$dist=Join-Path $root 'dist'
$dest=Join-Path $dist 'Pixelux'
$licenses=Join-Path $dest 'licenses'
New-Item -ItemType Directory -Path "$licenses" -Force | Out-Null
foreach($app in 'PixeluxShowcase.exe','PixeluxUI.exe','PixeluxGallery.exe','LumenLake.exe','PixeluxStarter.exe','PixeluxRuntime.exe','PixeluxBench.exe','PixeluxBake.exe') {
    $target=Join-Path $dest $app
    Copy-Item -LiteralPath (Join-Path $bin $app) -Destination $target -Force
    if (Get-Command strip -ErrorAction SilentlyContinue) {
        strip --strip-all "$target"
        if($LASTEXITCODE) {throw "strip failed"}
    }
}
Copy-Item -LiteralPath (Join-Path $root 'docs/遊び方.txt') -Destination $dest -Force
$notices=Join-Path $bin 'licenses'
if(!(Test-Path -LiteralPath (Join-Path $notices 'GLFW.txt'))) {
    throw 'Configure with PIXELUX_INSTALL=ON to prepare dependency notices.'
}
Get-ChildItem -LiteralPath $notices -File -Filter '*.txt' | Copy-Item -Destination $licenses -Force
Compress-Archive -LiteralPath $dest -DestinationPath (Join-Path $dist 'Pixelux-Windows-x64.zip') -Force
