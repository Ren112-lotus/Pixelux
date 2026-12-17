$ErrorActionPreference='Stop'
# Work on isolated copies to catch accidental execution of a script's body.
$files=Join-Path $PSScriptRoot '../tools/*.ps*'
$work=Join-Path (Get-Location) 'script-help/tools'
New-Item -ItemType Directory -Path $work -Force | Out-Null
Copy-Item -Path $files -Destination $work -Force
foreach($tool in Get-ChildItem -LiteralPath $work -Filter '*.ps1') {
    if($tool.Name -eq 'record-gallery.ps1' -and $PSVersionTable.PSVersion -lt [version]'7.4') {continue}
    if($PSVersionTable.PSVersion -lt [version]'7.2') {continue}
    $info=(& $tool.FullName --help-json) | ConvertFrom-Json
    $plain=(& $tool.FullName --help) -join ' '
    if($info.tool -ne $tool.Name -or !$info.options.Count -or !$plain.Contains($info.usage)) {
        throw "Bad script help for $($tool.Name)"
    }
}
