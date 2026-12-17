#requires -Version 7.2
param([string]$Build='build/game', [string]$ArchiveDir='',
    [Alias('Help','-help')][switch]$HelpText,
    [Alias('help-json','-help-json')][switch]$HelpJson
)
$ErrorActionPreference='Stop'
if($HelpText -or $HelpJson -or $Build -in '--help','--help-json') {
    Import-Module (Join-Path $PSScriptRoot 'CliHelp.psm1')
    Write-PixeluxHelp $MyInvocation.MyCommand 'Create the source, SDK and runtime archives with SHA-256 checksums.' ($HelpJson -or $Build -eq '--help-json')
    return
}
$root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
if(!$ArchiveDir) {
    $ArchiveDir=if(Test-Path -LiteralPath (Join-Path $root 'vendor')){'vendor'}else{'build/deps'}
}
$cache=[IO.Path]::GetFullPath($ArchiveDir,$root)
$project=Get-Content -LiteralPath (Join-Path $root 'CMakeLists.txt') -Raw
$archives=@{}
foreach($name in 'glfw','headers','lodepng','volk','box2d','json','lua','miniaudio','stb') {
    $path=Join-Path $cache "$name.zip"
    $hash=(Get-FileHash -Algorithm SHA256 -LiteralPath $path).Hash
    if($project -notmatch "pixelux_dependency\(\w+\s+$name\s+\S+\s+$hash\b") {
        throw "Source archive does not match CMakeLists.txt: $path"
    }
    $archives[$name]=$path
}
if(!(Test-Path -LiteralPath (Join-Path $root 'dist/Pixelux-Effects.html'))) {
    throw 'Run tools/catalogue.ps1 -Render before creating the complete archive.'
}
& (Join-Path $PSScriptRoot 'package.ps1') -Build $Build
& (Join-Path $PSScriptRoot 'sdk.ps1') -Build $Build
$include='.gitattributes','.gitignore','CMakeLists.txt','README.md','AGENTS.md','llms.txt','cmake','docs','examples','include','shaders','src',
         'tests','tools','dist/Pixelux','dist/Pixelux-Windows-x64.zip','dist/Pixelux-SDK-MinGW-x64.zip',
         'dist/Pixelux-Effects.html'
$dist=Join-Path $root 'dist'
$dest=Join-Path $dist 'Pixelux-Complete.zip'
$temp="$dest.$([Guid]::NewGuid().ToString('N')).tmp"
$zip=[IO.Compression.ZipFile]::Open($temp,[IO.Compression.ZipArchiveMode]::Create,[Text.Encoding]::UTF8)
try {
    foreach($relative in $include) {
        $files=Get-ChildItem -LiteralPath (Join-Path $root $relative) -Recurse -File -Force
        foreach($file in $files) {
            $entry=[IO.Path]::GetRelativePath($root,$file.FullName).Replace('\','/')
            $compression=if($file.Extension -in '.mp4','.zip','.png'){
                [IO.Compression.CompressionLevel]::NoCompression
            } else {
                [IO.Compression.CompressionLevel]::Optimal
            }
            [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,$file.FullName,$entry,$compression) | Out-Null
        }
    }
    foreach($name in $archives.Keys) {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
            $zip,$archives[$name],"vendor/$name.zip",[IO.Compression.CompressionLevel]::NoCompression) | Out-Null
    }
} finally {
    $zip.Dispose()
}
[IO.File]::Move($temp,$dest,$true)
$sums=foreach($name in 'Pixelux-Complete.zip','Pixelux-SDK-MinGW-x64.zip','Pixelux-Windows-x64.zip') {
    $hash=(Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $dist $name)).Hash.ToLowerInvariant()
    "$hash  $name"
}
Set-Content -LiteralPath (Join-Path $dist 'SHA256SUMS.txt') -Value $sums -Encoding utf8NoBOM
Get-Item -LiteralPath $dest | Select-Object FullName,Length
