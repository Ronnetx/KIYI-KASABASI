# Oyunu derler ve sinar. Birbirinden bagimsiz testler ayni anda calisir.
#   -Grup Tek      rota, girdi, birim, oynanis ve ardindan kayit testi (penceresiz)
#   -Grup Coop     1 sunucu + 3 oyuncu, sonra kopan oyuncunun donusu (penceresiz, gercek zamanli, ~2,5 dk)
#   -Grup Goruntu  ayni oynanisi cizerek oynar, Saved/Shots icine goruntu alir
param([ValidateSet('Hepsi','Tek','Coop','Goruntu')][string]$Grup = 'Hepsi', [switch]$DerlemeYok, [string]$Engine = "$env:USERPROFILE\Epic Games\UE_5.8\Engine")
$root = Split-Path $PSScriptRoot; $p = "$root\KiyiDefteri.uproject"; $log = "$root\Saved\Logs"; $map = '/Game/Maps/EskiRihtim'
$script:bad = 0
if (-not $DerlemeYok) {
    & "$Engine\Build\BatchFiles\Build.bat" KiyiDefteriEditor Win64 Development "-Project=$p" -WaitMutex | Select-String 'error|Result' | ForEach-Object { $_.Line }
    if ($LASTEXITCODE -ne 0) { exit 1 }
}
$common = @('-game', '-unattended', '-nosound', '-nosplash')
$fixed = @('-nullrhi', '-UseFixedTimeStep', '-FPS=60')
function Start-Test([string]$Name, [string[]]$Arg) {
    $f = "$log\T_$Name.log"; if (Test-Path $f) { Remove-Item $f }
    $x = Start-Process "$Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList (@($p) + $Arg + "-abslog=$f") -PassThru -WindowStyle Hidden
    $null = $x.Handle; $x
}
function Wait-Test([string]$Name, $Proc, [int]$Sec = 240) {
    if (-not $Proc.WaitForExit($Sec * 1000)) { $Proc.Kill(); "$Name : zaman asimi"; $script:bad++ }
    else { "$Name : cikis $($Proc.ExitCode)"; if ($Proc.ExitCode -ne 0) { $script:bad++ } }
    Get-Content "$log\T_$Name.log" -Encoding UTF8 | Select-String 'Display: (ROTA|GIRDI|OYUN (HATA|SONUC))|Test Completed|Fatal error|Assertion failed|Script Stack' | ForEach-Object { '   ' + ($_.Line -replace '^.*Display: ', '') }
}
if ($Grup -in 'Hepsi', 'Tek') {
    $a = Start-Test Rota (@($map) + $common + $fixed + '-RouteTest' + '-KayitYok')
    $b = Start-Test Girdi (@($map) + $common + $fixed + '-InputTest' + '-KayitYok')
    $c = Start-Test Birim @('"-ExecCmds=Automation RunTests KiyiDefteri;Quit"', '-nullrhi', '-unattended', '-nosound', '-nosplash')
    $d = Start-Test Oyna (@($map) + $common + $fixed + '-PlayTest' + '-Ad=Bot0' + '-Kayit=KiyiTest' + '-YeniOyun')
    Wait-Test Oyna $d
    $e = Start-Test Kayit (@($map) + $common + $fixed + '-LoadTest' + '-Ad=Bot0' + '-Kayit=KiyiTest')
    Wait-Test Rota $a; Wait-Test Girdi $b; Wait-Test Birim $c; Wait-Test Kayit $e
}
if ($Grup -in 'Hepsi', 'Coop') {
    $h = Start-Test Coop0 (@("$map`?listen") + $common + '-nullrhi' + '-CoopTest' + '-Bot=0' + '-Ad=Bot0' + '-KayitYok' + '-MULTIHOME=127.0.0.1')
    $t = 0; while ($t -lt 60 -and -not (Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue)) { Start-Sleep 1; $t++ }
    $g = 1..3 | ForEach-Object { Start-Test "Coop$_" (@("127.0.0.1`?Ad=Bot$_") + $common + '-nullrhi' + '-CoopTest' + "-Bot=$_") }
    1..3 | ForEach-Object { Wait-Test "Coop$_" $g[$_ - 1] }
    Start-Sleep 4
    $r = Start-Test Donen (@('127.0.0.1?Ad=Bot2') + $common + '-nullrhi')
    Wait-Test Coop0 $h 120
    if (-not $r.HasExited) { $r.Kill() }
}
if ($Grup -in 'Hepsi', 'Goruntu') {
    $s = Start-Test Goruntu (@($map) + $common + '-PlayTest' + '-Ad=Bot0' + '-Kayit=KiyiGoruntu' + '-YeniOyun' + '-RenderOffscreen' + '-ResX=1920' + '-ResY=1080' + '-windowed')
    Wait-Test Goruntu $s 420
}
if ($script:bad) { "$($script:bad) test basarisiz"; exit 1 }
'Hepsi gecti'
