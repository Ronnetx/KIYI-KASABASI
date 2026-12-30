# Tek bir atmosfer kipini calistirir. -Kip AtmosTest|AtmosShot|AtmosPerf
param([string]$Kip = 'AtmosShot', [string]$Kare = '', [int]$En = 1600, [int]$Boy = 900, [string]$Ek = '', [switch]$Ses, [string]$Engine = "$env:USERPROFILE\Epic Games\UE_5.8\Engine")
$root = Split-Path $PSScriptRoot; $f = "$root\Saved\Logs\A_$Kip$En.log"
$a = @("$root\KiyiDefteri.uproject", '/Game/Maps/EskiRihtim', '-game', '-unattended', '-nosound', '-nosplash', "-$Kip", '-Ad=Bot0', "-abslog=$f")
if ($Ses) { $a = $a | Where-Object { $_ -ne '-nosound' }; $a += '-Sessiz' }
if ($Kare) { $a += "-Kare=$Kare" }
if ($Ek) { $a += $Ek }
if ($Kip -eq 'AtmosTest') { $a += '-nullrhi', '-UseFixedTimeStep', '-FPS=60', '-Kayit=KiyiHava', '-YeniOyun' } else { $a += '-KayitYok', '-RenderOffscreen', "-ResX=$En", "-ResY=$Boy", '-windowed', '-ForceRes' }
$x = Start-Process "$Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList $a -PassThru -WindowStyle Hidden
$null = $x.Handle; if (-not $x.WaitForExit(540000)) { $x.Kill(); 'zaman asimi' }; "$Kip cikis $($x.ExitCode)"
Get-Content $f -Encoding UTF8 | Select-String 'OYUN (HATA|SONUC)|GRAFIK|Fatal error|Assertion failed|Failed to compile|error X|LogShaderCompilers: (Error|Warning)' | Select-Object -First 60 | ForEach-Object { $_.Line -replace '^.*Display: ', '' }
