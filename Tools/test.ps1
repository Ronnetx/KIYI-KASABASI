# Oyunu derler ve sinar. Birbirinden bagimsiz testler ayni anda calisir.
#   -Grup Tek      rota, girdi, birim, oynanis ve ardindan kayit testi (penceresiz)
#   -Grup Coop     1 sunucu + 3 oyuncu, sonra kopan oyuncunun donusu (penceresiz, gercek zamanli, ~5,5 dk)
#   -Grup Oturum   ana menuden kurma, listeden katilma, ayrilma, donme, kopma, ev sahibinin ayrilmasi
#   -Grup Ag       gecikmeli ve kayipli agda iki oyuncu (penceresiz, ~1 dk)
#   -Grup Goruntu  ayni oynanisi cizerek oynar, Saved/Shots icine goruntu alir
param([ValidateSet('Hepsi','Tek','Coop','Oturum','Ag','Goruntu')][string]$Grup = 'Hepsi', [switch]$DerlemeYok, [string]$Engine = "$env:USERPROFILE\Epic Games\UE_5.8\Engine")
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
    Get-Content "$log\T_$Name.log" -Encoding UTF8 | Select-String 'Display: (AG |ROTA|GIRDI|OYUN (HATA|SONUC))|Test Completed|Fatal error|Assertion failed|Script Stack' | ForEach-Object { '   ' + ($_.Line -replace '^.*Display: ', '') }
}
if ($Grup -in 'Hepsi', 'Tek') {
    $a = Start-Test Rota (@($map) + $common + $fixed + '-RouteTest' + '-KayitYok')
    $b = Start-Test Girdi (@($map) + $common + $fixed + '-InputTest' + '-KayitYok')
    $c = Start-Test Birim @('"-ExecCmds=Automation RunTests KiyiDefteri;Quit"', '-nullrhi', '-unattended', '-nosound', '-nosplash')
    $d = Start-Test Oyna (@($map) + $common + $fixed + '-PlayTest' + '-Ad=Bot0' + '-Kayit=KiyiTest' + '-YeniOyun')
    $n = Start-Test Npc (@($map) + $common + $fixed + '-NpcTest' + '-Ad=Bot0' + '-KayitYok')
    $g1 = Start-Test NpcGun (@($map) + $common + '-nullrhi' + '-UseFixedTimeStep' + '-FPS=30' + '-NpcDay' + '-Ad=Bot0' + '-KayitYok')
    $i = Start-Test Isletme (@($map) + $common + $fixed + '-BizTest' + '-Ad=Bot0' + '-Kayit=KiyiIsletme' + '-YeniOyun')
    # 2. surum kaydi her seferinde ozgun halinden acilir.
    Copy-Item "$root\Tools\veri\KiyiEski_surum2.sav" "$root\Saved\SaveGames\KiyiEski.sav" -Force
    $o = Start-Test EskiKayit (@($map) + $common + $fixed + '-LoadTest' + '-Ad=Bot0' + '-Kayit=KiyiEski')
    $hv = Start-Test Hava (@($map) + $common + $fixed + '-AtmosTest' + '-Ad=Bot0' + '-Kayit=KiyiHava' + '-YeniOyun')
    $w = Start-Test Meslek (@($map) + $common + $fixed + '-WorkTest' + '-Ad=Bot0' + '-KayitYok')
    $sr = Start-Test Surus (@($map) + $common + $fixed + '-RideTest' + '-Ad=Bot0' + '-KayitYok')
    $dv = Start-Test Devriye (@($map) + $common + $fixed + '-PatrolTest' + '-Ad=Bot0' + '-KayitYok')
    $sg = Start-Test Saglam (@($map) + $common + $fixed + '-SafeTest' + '-Ad=Bot0' + '-KayitYok')
    $sk = Start-Test SaglamKayit (@($map) + $common + $fixed + '-SafeSave' + '-Ad=Bot0' + '-Kayit=KiyiSaglam' + '-YeniOyun')
    Wait-Test Oyna $d
    $e = Start-Test Kayit (@($map) + $common + $fixed + '-LoadTest' + '-Ad=Bot0' + '-Kayit=KiyiTest')
    Wait-Test Rota $a; Wait-Test Girdi $b; Wait-Test Birim $c; Wait-Test Kayit $e; Wait-Test Npc $n 420; Wait-Test NpcGun $g1 420; Wait-Test EskiKayit $o; Wait-Test Isletme $i 420; Wait-Test Hava $hv 420; Wait-Test Meslek $w 420; Wait-Test Surus $sr 420; Wait-Test Saglam $sg 420; Wait-Test SaglamKayit $sk 420; Wait-Test Devriye $dv 420
    Wait-Test IsletmeKayit (Start-Test IsletmeKayit (@($map) + $common + $fixed + '-BizLoad' + '-Ad=Bot0' + '-Kayit=KiyiIsletme'))
}
if ($Grup -in 'Hepsi', 'Coop') {
    $h = Start-Test Coop0 (@("$map`?listen") + $common + '-nullrhi' + '-CoopTest' + '-Bot=0' + '-Ad=Bot0' + '-KayitYok' + '-MULTIHOME=127.0.0.1' + '-AgOlc')
    $t = 0; while ($t -lt 60 -and -not (Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue)) { Start-Sleep 1; $t++ }
    $g = 1..3 | ForEach-Object { Start-Test "Coop$_" (@("127.0.0.1`?Ad=Bot$_") + $common + '-nullrhi' + '-CoopTest' + "-Bot=$_") }
    $t = 0; while ($t -lt 90 -and -not (Select-String -Path "$log\T_Coop0.log" -Pattern 'TAMAM \| dort oyuncu' -Quiet -ErrorAction SilentlyContinue)) { Start-Sleep 1; $t++ }
    $f5 = Start-Test Fazla (@('127.0.0.1?Ad=Bot9') + $common + '-nullrhi' + '-OturumTest=Fazla' + '-Kim=FAZLATEST')
    1..3 | ForEach-Object { Wait-Test "Coop$_" $g[$_ - 1] 420 }
    Wait-Test Fazla $f5
    Start-Sleep 4
    $r = Start-Test Donen (@('127.0.0.1?Ad=Bot2') + $common + '-nullrhi')
    Wait-Test Coop0 $h 120
    if (-not $r.HasExited) { $r.Kill() }
}
if ($Grup -in 'Hepsi', 'Ag') {
    # Kotu internet: her yonde 120 ms (+-30) gecikme, %3 kayip. Konuk surer, iner, tamirhanede calisir, sunucu 4 sn donar.
    $net = $common + '-nullrhi' + '-PktLag=120' + '-PktLagVariance=30' + '-PktLoss=3' + '"-ExecCmds=t.MaxFPS 60"'
    $h = Start-Test AgKuran (@("$map`?listen") + $net + '-RideHost' + '-Ad=Bot0' + '-KayitYok' + '-MULTIHOME=127.0.0.1')
    $t = 0; while ($t -lt 60 -and -not (Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue)) { Start-Sleep 1; $t++ }
    $k = Start-Test AgKonuk (@('127.0.0.1?Ad=Bot1') + $net + '-RideGuest' + '-Ad=Bot1')
    Wait-Test AgKonuk $k; Wait-Test AgKuran $h
}
if ($Grup -in 'Hepsi', 'Oturum') {
    $lan = $common + '-nullrhi' + '-MULTIHOME=127.0.0.1'
    $h = Start-Test OturumKuran ($lan + '-OturumTest=Kuran' + '-Ad=Kuran' + '-Kim=KURANTEST' + '-Kayit=KiyiOturum')
    $k = Start-Test OturumKonuk ($lan + '-OturumTest=Konuk' + '-Ad=Konuk' + '-Kim=KONUKTEST')
    Wait-Test OturumKonuk $k
    $d = Start-Test OturumDonen (@('127.0.0.1') + $common + '-nullrhi' + '-OturumTest=Donen' + '-Ad=Konuk' + '-Kim=KONUKTEST')
    Wait-Test OturumDonen $d; Wait-Test OturumKuran $h
}
if ($Grup -in 'Hepsi', 'Goruntu') {
    $s = Start-Test Goruntu (@($map) + $common + '-PlayTest' + '-Ad=Bot0' + '-Kayit=KiyiGoruntu' + '-YeniOyun' + '-RenderOffscreen' + '-ResX=1920' + '-ResY=1080' + '-windowed' + '-ForceRes')
    $z = Start-Test GoruntuIsletme (@($map) + $common + '-BizTest' + '-Ad=Bot0' + '-Kayit=KiyiGoruntuIs' + '-YeniOyun' + '-RenderOffscreen' + '-ResX=1600' + '-ResY=900' + '-windowed' + '-ForceRes')
    $m = Start-Test GoruntuOturum ($common + '-OturumTest=Resim' + '-Ad=Oyuncu' + '-Kim=RESIMTEST' + '-Kayit=KiyiResim' + '-MULTIHOME=127.0.0.1' + '-RenderOffscreen' + '-ResX=1600' + '-ResY=900' + '-windowed' + '-ForceRes')
    $w = Start-Test GoruntuMeslek (@($map) + $common + '-WorkTest' + '-Ad=Bot0' + '-KayitYok' + '-RenderOffscreen' + '-ResX=1600' + '-ResY=900' + '-windowed' + '-ForceRes')
    $rs = Start-Test GoruntuSurus (@($map) + $common + '-RideTest' + '-Ad=Bot0' + '-KayitYok' + '-RenderOffscreen' + '-ResX=1600' + '-ResY=900' + '-windowed' + '-ForceRes')
    Wait-Test GoruntuOturum $m
    Wait-Test Goruntu $s 420; Wait-Test GoruntuIsletme $z 420; Wait-Test GoruntuMeslek $w 420; Wait-Test GoruntuSurus $rs 420
}
if ($script:bad) { "$($script:bad) test basarisiz"; exit 1 }
'Hepsi gecti'
