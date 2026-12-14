param([string]$Compiler="glslangValidator")
$ErrorActionPreference = 'Stop'
$dir = Join-Path $PSScriptRoot "../shaders"
foreach ($name in "material.comp","distance.comp","radiance.comp","channel.comp","post.comp","cull.comp","raster.comp","world.comp","particles.comp","indirect.comp","meter.comp","gaussian.comp","lens.comp","warp.comp","sort.comp","grade.comp","overlay.comp","present.vert","present.frag") {
    $file = Join-Path $dir $name
    & $Compiler -V "$file" -o "$file.spv"
    if ($LASTEXITCODE -ne 0) { throw "Could not compile $name" }
}
