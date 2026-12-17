param([string]$Compiler="glslangValidator",
    [Alias('Help','-help')][switch]$HelpText,
    [Alias('help-json','-help-json')][switch]$HelpJson
)
$ErrorActionPreference = 'Stop'
if($HelpText -or $HelpJson -or $Compiler -in '--help','--help-json') {
    Import-Module (Join-Path $PSScriptRoot 'CliHelp.psm1')
    Write-PixeluxHelp $MyInvocation.MyCommand 'Recompile embedded SPIR-V from GLSL sources.' ($HelpJson -or $Compiler -eq '--help-json')
    return
}
$dir = Join-Path $PSScriptRoot "../shaders"
foreach ($name in "material.comp","distance.comp","radiance.comp","channel.comp","post.comp","cull.comp","raster.comp","world.comp","particles.comp","indirect.comp","meter.comp","gaussian.comp","lens.comp","warp.comp","sort.comp","grade.comp","overlay.comp","present.vert","present.frag") {
    $file = Join-Path $dir $name
    & $Compiler -V "$file" -o "$file.spv"
    if ($LASTEXITCODE -ne 0) { throw "Could not compile $name" }
}
