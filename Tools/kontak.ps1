# Saved/Shots icindeki kareleri tek sayfada birlestirir. -Ad A01,A02 ... -> kontak.png
param([string[]]$Ad)
Add-Type -AssemblyName System.Drawing
$d = "$(Split-Path $PSScriptRoot)\Saved\Shots"; $f = $Ad | ForEach-Object { (Get-ChildItem "$d\$_*.png" | Select-Object -First 1).FullName }
$c = if ($f.Count -le 4) { 2 } else { 3 }; $r = [math]::Ceiling($f.Count / $c); $w = [int](1920 / $c); $h = [int]($w * 9 / 16)
$b = New-Object Drawing.Bitmap 1920, ($r * $h); $g = [Drawing.Graphics]::FromImage($b); $g.InterpolationMode = 'HighQualityBicubic'
for ($i = 0; $i -lt $f.Count; $i++) { $x = [Drawing.Image]::FromFile($f[$i]); $g.DrawImage($x, ($i % $c) * $w, [math]::Floor($i / $c) * $h, $w, $h); $x.Dispose() }
$b.Save("$d\kontak.png")
