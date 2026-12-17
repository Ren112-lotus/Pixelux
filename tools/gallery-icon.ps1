param([string]$Build='build/game',
    [Alias('Help','-help')][switch]$HelpText,
    [Alias('help-json','-help-json')][switch]$HelpJson
)
$ErrorActionPreference='Stop'
if($HelpText -or $HelpJson -or $Build -in '--help','--help-json') {
    Import-Module (Join-Path $PSScriptRoot 'CliHelp.psm1')
    Write-PixeluxHelp $MyInvocation.MyCommand 'Render the gallery application icon.' ($HelpJson -or $Build -eq '--help-json')
    return
}
$root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$bin=Join-Path $root $Build
$icons=Join-Path $bin 'gallery-branding'
cmake --build $bin --target pixelux_gallery_reel --parallel
if($LASTEXITCODE){throw 'Build failed'}
& (Join-Path $bin 'pixelux_gallery_reel.exe') --icons $icons
if($LASTEXITCODE){throw 'Icon rendering failed'}
$dest=Join-Path $root 'examples/gallery/moth.ico'
$sizes=16,24,32,48,64,128,256
$writer=[IO.BinaryWriter]::new([IO.File]::Open($dest,[IO.FileMode]::Create))
try {
    $writer.Write([uint16]0)
    $writer.Write([uint16]1)
    $writer.Write([uint16]$sizes.Count)
    $offset=6+16*$sizes.Count
    foreach($size in $sizes) {
        $length=(Get-Item -LiteralPath (Join-Path $icons "icon-$size.png")).Length
        $writer.Write([byte]($size % 256))
        $writer.Write([byte]($size % 256))
        $writer.Write([uint16]0)
        $writer.Write([uint16]1)
        $writer.Write([uint16]32)
        $writer.Write([uint32]$length)
        $writer.Write([uint32]$offset)
        $offset+=$length
    }
    foreach($size in $sizes) {
        $writer.Write([IO.File]::ReadAllBytes((Join-Path $icons "icon-$size.png")))
    }
} finally { $writer.Dispose() }
Copy-Item -LiteralPath (Join-Path $icons 'moth.png') -Destination (Join-Path $root 'docs/moth.png') -Force
