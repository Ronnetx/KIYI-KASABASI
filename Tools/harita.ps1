# Gorsel varliklari ve haritayi yeniden kurar. Secenek verilmezse yalnizca harita kurulur.
#   -Model modeller, -Malzeme malzemeler ve Niagara efektleri, -Ses ortam sesleri, -Hepsi tamami
param([switch]$Model, [switch]$Malzeme, [switch]$Ses, [switch]$Hepsi, [switch]$HaritaYok, [string]$Engine = "$env:USERPROFILE\Epic Games\UE_5.8\Engine")
$root = Split-Path $PSScriptRoot
$list = @()
if ($Model -or $Hepsi) { $list += 'model_uret.py', 'cevre_uret.py' }
if ($Malzeme -or $Hepsi) { $list += 'malzeme_kur.py', 'efekt_kur.py' }
if ($Ses -or $Hepsi) { & python "$PSScriptRoot\ses_uret.py"; $list += 'ses_uret.py' }
if (-not $HaritaYok) { $list += 'harita_kur.py' }
foreach ($s in $list) {
    $l = "$root\Saved\Logs\B_$s.log"
    $x = Start-Process "$Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList "$root\KiyiDefteri.uproject", "-ExecutePythonScript=$root\Tools\$s", '-EnablePlugins=GeometryScripting', '-unattended', '-nullrhi', '-nosplash', '-nosound', "-abslog=$l" -PassThru -WindowStyle Hidden
    $null = $x.Handle; if (-not $x.WaitForExit(280000)) { $x.Kill(); "$s : zaman asimi" }
    Get-Content $l -Encoding UTF8 | Select-String 'HARITA KURULDU|MODELLER BITTI|MALZEME BITTI|EFEKT BITTI|EFEKT .*HATA|ALAN |SES ALINDI|CATI |LogPython: (Error|Warning)|Fatal error|Failed to compile|baglanamadi' | ForEach-Object { $_.Line -replace '^.*(LogPython|LogTemp): ', '' }
}
