# The whole slice in one run, as a player goes it: builds the setup from this tree, installs it into an empty folder,
# presses Play in the installed launcher, clicks Start in the main menu and lets the autopilot win mission 1. Then
# uninstalls. Unseen, without sound, under the memory limit of tools/guard.py. Needs the game data.
#   pwsh -File tools/slice.ps1 [-NoBuild] [-Data <game folder>]
# The log ends up in .local/slice/slice.log. Nothing outside .local/slice is touched except the registry key
# HKCU\Software\re-futurecop-test, which the uninstall removes.
param([switch]$NoBuild, [string]$Data = "")
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot "machine.ps1")
if (-not $Data) {
	$Data = Join-Path $repo ".local/game"
	if (-not (Test-Path $Data)) { $Data = Join-Path (Get-MainWorktree $repo) ".local/game" }
}
$Data = (Resolve-Path $Data).Path
$env:FUTURECOP_BACKGROUND = "1"
$limitMinutes = 15

if (-not $NoBuild) { & (Join-Path $PSScriptRoot "build-setup.ps1") }

$root = Join-Path $repo ".local/slice"
if (Test-Path $root) { Remove-Item -LiteralPath $root -Recurse -Force }
New-Item -ItemType Directory -Force $root | Out-Null
$app = Join-Path $root "app"
$log = Join-Path $root "slice.log"
$setup = Join-Path $repo ".local/bin/re-futurecop-setup.exe"

function Say([string]$text) { $text | Tee-Object -FilePath $log -Append | Write-Host }
function Invoke-Setup([string]$switches) {
	$p = Start-Process $setup -ArgumentList "/S /testroot `"$root`" $switches" -Wait -PassThru
	Say "setup $switches`: exit $($p.ExitCode)"
	if ($p.ExitCode -ne 0) { throw "setup failed, see $root/re-futurecop-setup.log" }
}

Say "commit $(git -C $repo rev-parse --short HEAD)$(if (git -C $repo status --porcelain --untracked-files=no) { ' with local changes' })"
Say "setup sha256 $((Get-FileHash $setup -Algorithm SHA256).Hash.ToLower())"
$tmp = $env:TMP
$env:TMP = $root   # the log of the setup stays in the folder of the run
try { Invoke-Setup "/game `"$Data`"" } finally { $env:TMP = $tmp }

# What a player does: Start in the main menu (docs/menue.md), then the route of the autopilot test.
$route = Join-Path $root "run.route"
@("click 430 300", "mission") +
	(Get-Content (Join-Path $repo "tests/playthrough/01_griffith_park.route") -Encoding utf8) +
	@("wait 2000", "quit") | Set-Content $route -Encoding utf8NoBOM
$ini = Join-Path $app "futurecop.ini"
$lines = @(Get-Content $ini -Encoding utf8 | Where-Object { $_ -notmatch '^launcher_args=' })
$lines + "launcher_args=-skipintro -script `"$route`"" | Set-Content $ini -Encoding utf8NoBOM

$watch = [Diagnostics.Stopwatch]::StartNew()
$game = Join-Path $root "game.log"
$guard = "run --no-project `"$(Join-Path $PSScriptRoot 'guard.py')`" `"$(Join-Path $app 're-futurecop-launcher.exe')`" -ini `"$ini`" -play"
$p = Start-Process uv -ArgumentList $guard -WorkingDirectory $app -NoNewWindow -PassThru -RedirectStandardError $game
$null = $p.Handle   # else ExitCode stays empty
if (-not $p.WaitForExit($limitMinutes * 60000)) {
	taskkill /T /F /PID $p.Id | Out-Null
	Say (Get-Content $game -Raw)
	throw "no end after $limitMinutes minutes"
}
# Without the sound and spawn lines, thousands of them; game.log has all.
Say ((Get-Content $game | Where-Object { $_ -notmatch "^(sound|spawned actor) " }) -join "`n")
Say ("launcher -play: exit {0} after {1:n0} s" -f $p.ExitCode, $watch.Elapsed.TotalSeconds)
if ($p.ExitCode -ne 0) { throw "the run failed, log: $log" }
if (-not (Select-String -Path $game -SimpleMatch "mission won" -Quiet)) { throw "the game ended without the victory, log: $log" }

$env:TMP = $root
try { Invoke-Setup "/uninstall" } finally { $env:TMP = $tmp }
if (Test-Path (Join-Path $app "futurecop.exe")) { throw "the uninstall left the game behind" }
Say "slice: ok"
