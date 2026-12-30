# Arkadaslarin acabilecegi oyun klasorunu uretir. Unreal gerekmez.
#   powershell -ExecutionPolicy Bypass -File Tools\paket.ps1            (yayin surumu)
#   powershell -ExecutionPolicy Bypass -File Tools\paket.ps1 -Deneme    (test kipleri ve gunluk acik)
param([string]$Engine = "$env:USERPROFILE\Epic Games\UE_5.8\Engine", [switch]$Deneme)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$ad = if ($Deneme) { 'Deneme' } else { 'KiyiDefteri' }
$kip = if ($Deneme) { 'Development' } else { 'Shipping' }
$out = Join-Path $root "Saved\Paket\$ad"
$log = Join-Path $root "Saved\Logs\paket_$ad.log"
if (-not (Test-Path (Join-Path $root 'Content\Characters\Mannequins'))) { throw 'Once Tools\manken_al.ps1 calistir: karakterler olmadan paket eksik cikar.' }
New-Item -ItemType Directory -Force (Split-Path $log) | Out-Null
& cmd /c "`"$Engine\Build\BatchFiles\RunUAT.bat`" BuildCookRun -project=`"$root\KiyiDefteri.uproject`" -noP4 -platform=Win64 -clientconfig=$kip -build -cook -stage -pak -iostore -package -archive -archivedirectory=`"$out`" -utf8output > `"$log`" 2>&1"
if ($LASTEXITCODE -ne 0) { Get-Content $log -Tail 25; throw "Paket olmadi, gunluk: $log" }
Copy-Item (Join-Path $PSScriptRoot 'paket_oku.txt') (Join-Path $out 'Windows\OKU.txt') -Force
Write-Output "Hazir: $out\Windows"
