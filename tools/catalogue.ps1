#Requires -Version 7.2
param([string]$Build='build/game',[string]$Frames='build/comparisons',[switch]$Render,
    [Alias('Help','-help')][switch]$HelpText,
    [Alias('help-json','-help-json')][switch]$HelpJson
)
$ErrorActionPreference='Stop'
if($HelpText -or $HelpJson -or $Build -in '--help','--help-json') {
    Import-Module (Join-Path $PSScriptRoot 'CliHelp.psm1')
    Write-PixeluxHelp $MyInvocation.MyCommand 'Generate the effect comparison HTML and catalogue.' ($HelpJson -or $Build -eq '--help-json')
    return
}
$root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$dir=Join-Path $root $Frames
if($Render) {
    $bin=Join-Path $root $Build
    cmake --build $bin --target pixelux_gallery_test --parallel
    if($LASTEXITCODE){throw 'Gallery test build failed'}
    & (Join-Path $bin 'pixelux_gallery_test.exe') --export "$dir"
    if($LASTEXITCODE){throw 'One or more comparisons failed'}
}
$csv=Join-Path $dir 'comparison.csv'
$report=Import-Csv -LiteralPath $csv
if($report.Count -ne 154){throw 'Expected the complete 154-entry comparison report. Use -Render.'}
$rows=Get-Content -Encoding utf8 -LiteralPath (Join-Path $root 'examples/gallery/catalogue.inc')
$groups='基本レンダリング','ライティング・シャドウ','空間・環境表現','水面・マテリアル表現','パーティクル・VFX',
        '光学・レンズ','色彩・階調','ピクセルアート','レトロディスプレイ','歪み・特殊効果'
$images=[Collections.Generic.List[string]]::new()
$hashes=@{}
function Get-ImageSlot([string]$imageName) {
    $path=Join-Path $dir $imageName
    $bytes=[IO.File]::ReadAllBytes($path)
    $key=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes))
    if(!$hashes.ContainsKey($key)) {
        $hashes[$key]=$images.Count
        $images.Add([Convert]::ToBase64String($bytes))
    }
    return $hashes[$key]
}
$items=foreach($row in $rows) {
    if($row -notmatch '^PX_EFFECT\((\w+), (\d+), (\d+), (true|false), "([^"]+)", "([^"]+)", "([^"]+)", "([^"]+)"\)$'){
        throw "Unexpected catalogue line $row"
    }
    $id=[int]$Matches[2]
    $stats=$report[$id-1]
    if([int]$stats.id -ne $id -or $stats.name -ne $Matches[5] -or [int]$stats.pixels_changed -lt 32 -or
        [int]$stats.maximum_difference -lt 8 -or $stats.split_mismatches -ne '0'){
        throw "Missing or failed comparison for $id"
    }
    [ordered]@{
        id=$id;group=[int]$Matches[3];star=$Matches[4] -eq 'true';name=$Matches[5]
        jp=$Matches[6];api=$Matches[7];tip=$Matches[8];width=[int]$stats.width;height=[int]$stats.height
        changed=[int]$stats.pixels_changed
        off=Get-ImageSlot ('{0:D3}-off.png' -f $id)
        on=Get-ImageSlot ('{0:D3}-on.png' -f $id)
    }
}
if($items.Count -ne 154 -or ($items | Where-Object {$_.star}).Count -ne 19){throw 'Incorrect item count'}
$dist=Join-Path $root 'dist'
New-Item -ItemType Directory -Path "$dist" -Force | Out-Null
$logo=[Convert]::ToBase64String([IO.File]::ReadAllBytes((Join-Path $root 'docs/moth.png')))
$template=Get-Content -Encoding utf8 -Raw -LiteralPath (Join-Path $PSScriptRoot 'atlas.html')
$catalogue=ConvertTo-Json -InputObject ([ordered]@{groups=$groups;entries=$items}) -Compress -Depth 5 -EscapeHandling EscapeHtml
$html=$template.Replace('{{ICON}}',$logo).Replace('{{CATALOGUE}}',$catalogue)
# Identical baselines share a single PNG. The HTML file needs no server or runtime.
$tag='{{PICTURES}}'
$idx=$html.IndexOf($tag)
if($idx -lt 0){throw 'Missing pictures placeholder'}
$atlas=Join-Path $dist 'Pixelux-Effects.html'
$writer=[IO.StreamWriter]::new($atlas,$false,[Text.UTF8Encoding]::new($false))
try {
    $writer.Write($html.Substring(0,$idx))
    $writer.Write('[')
    for($i=0;$i -lt $images.Count;++$i) {
        if($i -gt 0){$writer.Write(',')}
        $writer.Write('"')
        $writer.Write($images[$i])
        $writer.Write('"')
    }
    $writer.Write(']')
    $writer.Write($html.Substring($idx+$tag.Length))
} finally {$writer.Dispose()}

$lines=[Collections.Generic.List[string]]::new()
$lines.Add('# Pixelux エフェクト一覧')
$lines.Add('')
$lines.Add('全154項目のうち、★は優先指定の19項目です。ギャラリーで番号を入力して Enter を押すと、該当するシーンへ移動します。F で★だけを巡回できます。')
$lines.Add('')
$lines.Add('[操作と実装ガイド](../README.md) ・ [★19項目の動画](PixeluxGallery.mp4) ・ [静止画を比較](../dist/Pixelux-Effects.html) ・ [画素比較の記録](comparison.csv)')
$lines.Add('')
$lines.Add('番号のリンクから比較ページの該当箇所へ移動できます。比較画像は時刻 0.86 秒の出力です。ゲーム上での挙動はデモで確認してください。')
$lines.Add('')
$lines.Add('## 優先項目')
$lines.Add('')
$lines.Add(($items | Where-Object {$_.star} | ForEach-Object {'[{0:D3} {1}](../dist/Pixelux-Effects.html#{0:D3})' -f $_.id,$_.name}) -join ' ・ ')
$lines.Add('')
$group=-1
$code=[char]96
foreach($item in $items) {
    if($group -ne $item.group) {
        $group=$item.group
        $lines.Add('')
        $lines.Add("## $($groups[$group])")
        $lines.Add('')
        $lines.Add('| 番号 | 項目 | C++ API | 見どころ |')
        $lines.Add('|---|---|---|---|')
    }
    $label=if($item.star){'★ '}else{''}
    $lines.Add(('| [{0:D3}](../dist/Pixelux-Effects.html#{0:D3}) | {1}{2}<br>{3} | {4}{5}{4} | {6} |' -f
        $item.id,$label,$item.name,$item.jp,$code,$item.api,$item.tip))
}
$lines.Add('')
$lines.Add('この一覧は [catalogue.inc](../examples/gallery/catalogue.inc) から [catalogue.ps1](../tools/catalogue.ps1) で生成しています。')
[IO.File]::WriteAllLines((Join-Path $root 'docs/Effects.md'),$lines,[Text.UTF8Encoding]::new($false))
Copy-Item -LiteralPath $csv -Destination (Join-Path $root 'docs/comparison.csv') -Force
Write-Output "$($items.Count) effects, $($images.Count) distinct PNG files, $atlas"
