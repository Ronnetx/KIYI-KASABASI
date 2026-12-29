# Epic'in hazir mankenini kurulu motordan projeye kopyalar. Lisansi geregi depoda durmaz.
param([string]$Engine = "$env:USERPROFILE\Epic Games\UE_5.8\Engine")
$from = Join-Path (Split-Path $Engine) 'Templates\TemplateResources\High\Characters\Content'
$to = Join-Path (Split-Path $PSScriptRoot) 'Content\Characters'
if (-not (Test-Path "$from\Mannequins")) { "Manken bulunamadi: $from  (-Engine ile motor klasorunu ver)"; exit 1 }
$n = 0
foreach ($f in Get-Content "$PSScriptRoot\manken.txt") {
    if (-not $f) { continue }
    $null = New-Item -ItemType Directory -Force (Split-Path "$to\$f")
    Copy-Item "$from\$f" "$to\$f" -Force -ErrorAction Stop; $n++
}
"$n dosya kopyalandi"
