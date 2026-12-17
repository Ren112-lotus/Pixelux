#requires -Version 7.2
param([string]$Jobs='8',
    [Alias('Help','-help')][switch]$HelpText,
    [Alias('help-json','-help-json')][switch]$HelpJson
)
$ErrorActionPreference='Stop'
if($HelpText -or $HelpJson -or $Jobs -in '--help','--help-json') {
    Import-Module (Join-Path $PSScriptRoot 'CliHelp.psm1')
    Write-PixeluxHelp $MyInvocation.MyCommand 'Check archive hashes and rebuild desktop and CPU-only SDK consumers.' ($HelpJson -or $Jobs -eq '--help-json')
    return
}
if($Jobs -notmatch '^[0-9]+$' -or [int]$Jobs -notin 1..256) {throw 'Jobs must be between 1 and 256'}
$root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$dist=Join-Path $root 'dist'
$work=Join-Path $root ('build/verify-'+[guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $work | Out-Null
Write-Output "Checking packages in $work"

function Invoke-PixeluxCheck([string]$File,[string[]]$Arguments) {
    & $File @Arguments
    if($LASTEXITCODE) {throw "Command failed ($LASTEXITCODE) $File $Arguments"}
}
function Assert-PixeluxMatch([string]$Left,[string]$Right) {
    if((Get-FileHash -LiteralPath $Left).Hash -ne (Get-FileHash -LiteralPath $Right).Hash) {
        throw "Files differ $Left and $Right"
    }
}

$hashes=@{}
foreach($line in Get-Content -LiteralPath (Join-Path $dist 'SHA256SUMS.txt')) {
    $sum,$file=$line.Split('  ',2,[StringSplitOptions]::None)
    if(!$file -or $file -ne [System.IO.Path]::GetFileName($file)) { throw 'Invalid checksum entry' }
    if($sum -ne (Get-FileHash -LiteralPath (Join-Path $dist $file)).Hash) {throw "Checksum failed $file"}
    $hashes[$file]=$sum
}
$packages=@{'full'='Pixelux-Complete.zip';'kit'='Pixelux-SDK-MinGW-x64.zip';'win'='Pixelux-Windows-x64.zip'}
foreach($pair in $packages.GetEnumerator()) {
    if(!$hashes.ContainsKey($pair.Value)) {throw "Missing checksum $($pair.Value)"}
    [IO.Compression.ZipFile]::ExtractToDirectory((Join-Path $dist $pair.Value),(Join-Path $work $pair.Key))
}
$full=Join-Path $work 'full'
$win=Join-Path $work 'win/Pixelux'
$sdk=Join-Path $work 'kit/PixeluxSDK'
$consumer=Join-Path $work 'consumer'
$minimal=Join-Path $work 'minimal'
foreach($name in 'Pixelux-SDK-MinGW-x64.zip','Pixelux-Windows-x64.zip') {
    Assert-PixeluxMatch (Join-Path $dist $name) (Join-Path $full "dist/$name")
}
foreach($name in 'PixeluxShowcase','PixeluxGallery','PixeluxStarter','PixeluxRuntime','PixeluxUI',
        'PixeluxBake','PixeluxBench','LumenLake','PixeluxDoctor','PixeluxAgent','PixeluxReplay') {
    Assert-PixeluxMatch "$win/$name.exe" "$full/dist/Pixelux/$name.exe"
    $help=Invoke-PixeluxCheck "$win/$name.exe" @('--help-json') | ConvertFrom-Json
    if($help.tool -ne $name -or !$help.version) {throw "Invalid help for $name"}
}
foreach($file in 'include/pixelux/pipeline.hpp','include/pixelux/version.hpp','share/Pixelux/docs/Pixelux15.md',
                  'include/pixelux/agent.hpp','include/pixelux/observation.hpp','include/pixelux/headless.hpp',
                  'include/pixelux/hash.hpp','include/pixelux/tape.hpp','include/pixelux/diagnostics.hpp',
                  'include/pixelux/performance.hpp','include/pixelux/capture.hpp','include/pixelux/reload.hpp',
                  'bin/PixeluxDoctor.exe','bin/PixeluxReplay.exe','bin/PixeluxAgent.exe','AGENTS.md','llms.txt',
                  'share/Pixelux/docs/Agent.md','share/Pixelux/docs/Diagnostics.md','share/Pixelux/tools/agent-smoke.py',
                  'share/Pixelux/docs/FourLights.png','include/pixelux/quality.hpp','include/pixelux/controller.hpp','share/Pixelux/docs/Pixelux12.md',
                  'share/Pixelux/docs/Showcase.png','share/Pixelux/docs/Astra.md','bin/PixeluxBake.exe') {
    if(!(Test-Path -LiteralPath (Join-Path $sdk $file))) {throw "Missing SDK file $file"}
}
foreach($name in 'AGENTS.md','llms.txt','docs/Agent.md','docs/Diagnostics.md','tools/measure-build.ps1') {
    Assert-PixeluxMatch "$root/$name" "$full/$name"
}
Invoke-PixeluxCheck "$win/PixeluxAgent.exe" @('--ticks','120','--record',"$work/game.tape",'--hash',"$work/ref.jsonl")
Invoke-PixeluxCheck "$sdk/bin/PixeluxReplay.exe" @('inspect',"$work/game.tape")
Invoke-PixeluxCheck "$sdk/bin/PixeluxAgent.exe" @('--replay',"$work/game.tape",'--verify',"$work/ref.jsonl",'--hash',"$work/sdk.jsonl")
Invoke-PixeluxCheck "$win/PixeluxReplay.exe" @('diff',"$work/ref.jsonl","$work/sdk.jsonl")
Assert-PixeluxMatch "$work/ref.jsonl" "$work/sdk.jsonl"
Invoke-PixeluxCheck "$sdk/bin/PixeluxDoctor.exe" @('--json',"$full/docs/astra")
Invoke-PixeluxCheck "$win/PixeluxShowcase.exe" @('--check')
Invoke-PixeluxCheck "$win/PixeluxShowcase.exe" @('--capture',"$work/win.png")
Invoke-PixeluxCheck "$win/PixeluxShowcase.exe" @('--mode','15','--capture',"$work/lights.png")
Invoke-PixeluxCheck "$win/PixeluxShowcase.exe" @('--sound',"$work/lake.wav")
Invoke-PixeluxCheck "$win/PixeluxBake.exe" @('pack',"$work/demo.pxa","$work/win.png","$work/lake.wav")
Invoke-PixeluxCheck "$sdk/bin/PixeluxBake.exe" @('verify',"$work/demo.pxa")
Invoke-PixeluxCheck cmake @('-S',"$sdk/share/Pixelux/sample",'-B',$consumer,'-G','Ninja',
    '-DCMAKE_BUILD_TYPE=Release',"-DCMAKE_PREFIX_PATH=$sdk")
Invoke-PixeluxCheck cmake @('--build',$consumer,'--parallel',$Jobs)
Invoke-PixeluxCheck "$consumer/PixeluxShowcase.exe" @('--capture',"$work/sdk.png")
Assert-PixeluxMatch "$work/win.png" "$work/sdk.png"
Invoke-PixeluxCheck "$consumer/PixeluxShowcase.exe" @('--mode','15','--capture',"$work/lights-sdk.png")
Assert-PixeluxMatch "$work/lights.png" "$work/lights-sdk.png"
Invoke-PixeluxCheck "$consumer/Inspect.exe" @()
Invoke-PixeluxCheck "$consumer/Agent.exe" @('--replay',"$work/game.tape",'--verify',"$work/ref.jsonl")
Invoke-PixeluxCheck cmake @('-S',"$full/tests/legacy",'-B',"$work/legacy",'-G','Ninja',
    '-DCMAKE_BUILD_TYPE=Release',"-DCMAKE_PREFIX_PATH=$sdk")
Invoke-PixeluxCheck cmake @('--build',"$work/legacy",'--parallel',$Jobs)
Invoke-PixeluxCheck "$work/legacy/Legacy.exe" @("$work/legacy-data")
Assert-PixeluxMatch "$full/tests/fixtures/v12/tape.json" "$work/legacy-data/tape.json"
Assert-PixeluxMatch "$full/tests/fixtures/v12/save.json" "$work/legacy-data/save.json"
Assert-PixeluxMatch "$full/tests/fixtures/v12/archive.pxa" "$work/legacy-data/archive.pxa"
Invoke-PixeluxCheck "$win/PixeluxUI.exe" @('--capture',"$work/ui-win.png")
Invoke-PixeluxCheck "$consumer/PixeluxUI.exe" @('--capture',"$work/ui-sdk.png")
Assert-PixeluxMatch "$work/ui-win.png" "$work/ui-sdk.png"

# Each dependency is resolved from the source package's vendor directory.
Invoke-PixeluxCheck cmake @('-S',$full,'-B',$minimal,'-G','Ninja','-DCMAKE_BUILD_TYPE=Release',
    '-DPIXELUX_WITH_AUDIO=OFF','-DPIXELUX_WITH_PHYSICS=OFF','-DPIXELUX_WITH_LUA=OFF',
    '-DPIXELUX_BUILD_MODULES=OFF','-DPIXELUX_TEST_VULKAN=ON','-DPIXELUX_BUILD_BENCHMARK=OFF')
Invoke-PixeluxCheck cmake @('--build',$minimal,'--parallel',$Jobs,'--target','PixeluxShowcase',
    'pixelux_headers','pixelux_guide','px_api_test','px_legacy_data_test','px_pipeline_test','px_regions_test','px_game_clock_test',
    'PixeluxBake','px_ui_test','px_ui_design_test','px_ui_controls_test','px_motion_test',
    'px_controller_test','px_retained_test','px_optics_test','px_debug_test','px_content_test')
Invoke-PixeluxCheck ctest @('--test-dir',$minimal,'--output-on-failure','-R',
    '^(api|legacy_data|pipeline|regions|game_clock|ui|ui_design|ui_controls|motion|controller|optics|retained|debug|content|showcase|bake)$')
# Rebuild without a window system, Vulkan loader or optional middleware.
$cpu=Join-Path $work 'headless'
$cpuKit=Join-Path $work 'relocated cpu kit'
Invoke-PixeluxCheck cmake @('-S',$full,'-B',$cpu,'-G','Ninja','-DCMAKE_BUILD_TYPE=Release',
    '-DPIXELUX_WITH_VULKAN=OFF','-DPIXELUX_WITH_AUDIO=OFF','-DPIXELUX_WITH_PHYSICS=OFF','-DPIXELUX_WITH_LUA=OFF')
foreach($name in 'glfw','headers','vkloader','px_box2d','px_miniaudio','px_lua') {
    if(Test-Path -LiteralPath "$cpu/_deps/$name-src"){throw "Unexpected dependency $name in CPU build"}
}
Invoke-PixeluxCheck cmake @('--build',$cpu,'--parallel',$Jobs,'--target','all','pixelux_headers','pixelux_guide')
Invoke-PixeluxCheck ctest @('--test-dir',$cpu,'--output-on-failure')
Invoke-PixeluxCheck cmake @('--install',$cpu,'--prefix',$cpuKit)
foreach($kit in @($sdk,$cpuKit)) {
    $desktop=if($kit -eq $sdk){'ON'}else{'OFF'}
    $contracts=Join-Path $work "contracts-$desktop"
    Invoke-PixeluxCheck cmake @('-S',"$full/tests/sdk",'-B',$contracts,'-G','Ninja',
        '-DCMAKE_BUILD_TYPE=Release',"-DCMAKE_PREFIX_PATH=$kit","-DEXPECT_DESKTOP=$desktop")
    Invoke-PixeluxCheck cmake @('--build',$contracts,'--parallel',$Jobs)
    Invoke-PixeluxCheck ctest @('--test-dir',$contracts,'--output-on-failure')
}
Invoke-PixeluxCheck cmake @('-S',"$cpuKit/share/Pixelux/sample",'-B',"$work/inspection",'-G','Ninja',
    '-DCMAKE_BUILD_TYPE=Release',"-DCMAKE_PREFIX_PATH=$cpuKit")
Invoke-PixeluxCheck cmake @('--build',"$work/inspection",'--parallel',$Jobs)
Invoke-PixeluxCheck "$work/inspection/Inspect.exe" @()
Invoke-PixeluxCheck "$work/inspection/Agent.exe" @('--replay',"$work/game.tape",'--verify',"$work/ref.jsonl")
Write-Output "Release verified in $work"
