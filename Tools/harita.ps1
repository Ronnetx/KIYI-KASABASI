# Modelleri (-Model) ve haritayi yeniden kurar.
param([switch]$Model, [string]$Engine = "$env:USERPROFILE\Epic Games\UE_5.8\Engine")
$root = Split-Path $PSScriptRoot
$list = @('harita_kur.py'); if ($Model) { $list = @('model_uret.py') + $list }
foreach ($s in $list) {
    $l = "$root\Saved\Logs\B_$s.log"
    $x = Start-Process "$Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList "$root\KiyiDefteri.uproject", "-ExecutePythonScript=$root\Tools\$s", '-EnablePlugins=GeometryScripting', '-unattended', '-nullrhi', '-nosplash', '-nosound', "-abslog=$l" -PassThru -WindowStyle Hidden
    $null = $x.Handle; if (-not $x.WaitForExit(280000)) { $x.Kill(); 'zaman asimi' }
    Get-Content $l -Encoding UTF8 | Select-String 'HARITA KURULDU|MODELLER BITTI|LogPython: (Error|Warning)|Fatal error|Failed to compile|baglanamadi' | ForEach-Object { $_.Line -replace '^.*LogPython: ', '' }
}
