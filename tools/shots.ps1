# Erzeugt alle Galerie-Bilder neu und schreibt die Galerie ins README.
#   pwsh -File tools/shots.ps1 [-Copy <ordner>]   Bilder aufnehmen (braucht Spieldaten und tools/build.ps1)
#   pwsh -File tools/shots.ps1 -Check             nur prüfen: Galerie im README passt zu docs/images/shots.txt,
#                                                 alle Bilder da
# Vorlage: re-playbook/templates/tools/shots.ps1 (HANDBUCH.md Abschnitt 21). Die dritte Spalte in shots.txt ist
# entweder "<Karte> <Bildnummer>" aus dem Lauf des Autopiloten durch diesen Einsatz (ändert sich die Route, Nummern neu
# wählen) oder eine eigene Szene "<Schalter> :: <Skriptbefehl>; <Skriptbefehl>", nach der das Bild aufgenommen wird. Gleiche Eingaben
# geben das gleiche Bild.
param([string]$Copy = "", [switch]$Check)
$ErrorActionPreference = "Stop"

# Projekt
$Every = 75                              # Schritte zwischen zwei Bildern des Laufs
$Routes = @{ M2C = "01_griffith_park"; M3A = "02_zuma_beach"; M3B = "03_la_brea_tar_pits"; OV = "04_venice_beach"; M1A1 = "05_hells_gate_prison"; Un = "06_studio_city"; LAX1 = "07_lax_spaceport_1"; LAX2 = "07_lax_spaceport_2" }
$Switches = @{ M3B = "-weapons 0 3 0"; OV = "-weapons 0 2 2"; M1A1 = "-weapons 2 0 0" }  # Waffen, mit denen die Route gewinnt
$Frame = '^(\w+) (\d+)$'                 # "<Karte> <Bildnummer>"
$Limit = 300                             # Sekunden für den Lauf
$Width = 1024                            # Breite der JPEGs im Repo

$repo = Split-Path -Parent $PSScriptRoot
$images = Join-Path $repo "docs/images"
$list = Join-Path $images "shots.txt"
if (-not (Test-Path $list)) { throw "docs/images/shots.txt fehlt" }
$shots = Get-Content $list -Encoding utf8 | Where-Object { $_.Trim() -and -not $_.TrimStart().StartsWith("#") } | ForEach-Object {
	$name, $caption, $argLine = $_ -split "\|", 3 | ForEach-Object { $_.Trim() }
	if ($name -notmatch '^[a-z0-9-]+$') { throw "Name '$name' in shots.txt: nur a-z, 0-9 und -" }
	[pscustomobject]@{ Name = $name; Caption = $caption; Take = $argLine }
}

function Get-Gallery {
	$rows = @("| | |", "|---|---|")
	for ($i = 0; $i -lt $shots.Count; $i += 2) {
		$cells = foreach ($s in $shots[$i..([Math]::Min($i + 1, $shots.Count - 1))]) { "![$($s.Caption)](docs/images/$($s.Name).jpg)<br>$($s.Caption)" }
		if (@($cells).Count -eq 1) { $cells = @($cells) + "" }
		$rows += "| $($cells -join ' | ') |"
	}
	return ($rows -join "`n")
}

function Set-Gallery([string]$text) {
	$block = "<!-- gallery:start -->`n$(Get-Gallery)`n<!-- gallery:end -->"
	if ($text -match "<!-- gallery:start -->") { return [regex]::Replace($text, "(?s)<!-- gallery:start -->.*?<!-- gallery:end -->", { param($m) $block }) }
	return $text.TrimEnd() + "`n`n## Screenshots`n`n$block`n"
}

$readmePath = Join-Path $repo "README.md"
$readme = (Get-Content $readmePath -Raw -Encoding utf8) -replace "`r`n", "`n"

if ($Check) {
	$missing = @($shots | Where-Object { -not (Test-Path (Join-Path $images "$($_.Name).jpg")) } | ForEach-Object { "docs/images/$($_.Name).jpg" })
	$stale = (Set-Gallery $readme) -ne $readme
	if ($missing.Count) { Write-Host "Bilder fehlen: $($missing -join ', ')" }
	if ($stale) { Write-Host "Galerie im README passt nicht zu docs/images/shots.txt: pwsh -File tools/shots.ps1" }
	if ($missing.Count -or $stale) { exit 1 }
	Write-Host "Galerie passt ($($shots.Count) Bilder)"
	exit 0
}

Add-Type -AssemblyName System.Drawing
# Worktrees haben keine eigenen Spieldaten: die des Hauptarbeitsbaums.
. (Join-Path $PSScriptRoot "machine.ps1")
$game = Join-Path $repo ".local/game"
if (-not (Test-Path $game)) { $game = Join-Path (Get-MainWorktree $repo) ".local/game" }
$tmp = Join-Path $repo ".local/shots"
if (Test-Path $tmp) { Remove-Item $tmp -Recurse -Force }
New-Item -ItemType Directory -Force $tmp | Out-Null
$env:FUTURECOP_BACKGROUND = "1"

# Ein Lauf der Engine nach Skript; $switches stehen hinten und gewinnen (etwa -res).
function Invoke-Engine([string]$name, [string]$switches, [string[]]$lines) {
	$script = Join-Path $tmp "$name.route"
	$lines | Set-Content $script -Encoding utf8NoBOM
	$argv = "-data `"$game`" -res 1280x720 $switches -script `"$script`""
	$p = Start-Process (Join-Path $repo ".local/bin/futurecop.exe") -ArgumentList $argv -WindowStyle Minimized -PassThru
	if (-not $p.WaitForExit($Limit * 1000)) { $p.Kill(); throw "${name}: Zeitgrenze" }
	if ($p.ExitCode -ne 0) { throw "${name}: Exit $($p.ExitCode)" }
}

$maps = $shots | Where-Object { $_.Take -match $Frame } | ForEach-Object { ($_.Take -split " ")[0] } | Select-Object -Unique
foreach ($map in $maps) {
	if (-not $Routes.ContainsKey($map)) { throw "Karte '$map' in shots.txt: keine Route in `$Routes" }
	$film = Join-Path $tmp $map
	New-Item -ItemType Directory -Force $film | Out-Null
	$route = Get-Content (Join-Path $repo "tests/playthrough/$($Routes[$map]).route") -Encoding utf8
	Invoke-Engine "autopilot-$map" "-level $map -play $($Switches[$map])" (@("film $Every $film") + $route)
}
foreach ($s in $shots | Where-Object { $_.Take -notmatch $Frame }) {
	$switches, $steps = $s.Take -split "::", 2
	if (-not $steps) { throw "$($s.Name): weder '<Karte> <Bildnummer>' noch '<Schalter> :: <Befehle>'" }
	$lines = @($steps -split ";" | ForEach-Object { $_.Trim() }) + "shot $(Join-Path $tmp "$($s.Name).bmp")"
	Invoke-Engine $s.Name $switches.Trim() $lines
}
$jpeg = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq "image/jpeg" }
$quality = [System.Drawing.Imaging.EncoderParameters]::new(1)
$quality.Param[0] = [System.Drawing.Imaging.EncoderParameter]::new([System.Drawing.Imaging.Encoder]::Quality, [long]88)
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
foreach ($s in $shots) {
	$bmp = Join-Path $tmp $(if ($s.Take -match $Frame) { "{0}/{1:d6}.bmp" -f $Matches[1], [int]$Matches[2] } else { "$($s.Name).bmp" })
	if (-not (Test-Path $bmp)) { throw "$($s.Name): Bild $($s.Take) gibt es nicht" }
	$src = [System.Drawing.Image]::FromFile($bmp)
	$h = [int][Math]::Round($src.Height * $Width / $src.Width)
	$dst = [System.Drawing.Bitmap]::new($Width, $h)
	$g = [System.Drawing.Graphics]::FromImage($dst)
	$g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
	$g.DrawImage($src, 0, 0, $Width, $h)
	$g.Dispose(); $src.Dispose()
	$out = Join-Path $images "$($s.Name).jpg"
	$dst.Save($out, $jpeg, $quality)
	$dst.Dispose()
	if ($Copy) {
		New-Item -ItemType Directory -Force $Copy | Out-Null
		Copy-Item $out (Join-Path $Copy "$stamp-$($s.Name).jpg")
	}
	Write-Host "$($s.Name): $out"
}
[System.IO.File]::WriteAllText($readmePath, (Set-Gallery $readme), [System.Text.UTF8Encoding]::new($false))
Write-Host "Galerie im README aktualisiert ($($shots.Count) Bilder)"
