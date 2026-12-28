# Builds futurecop.exe, the launcher, the setup, fcdump.exe and futurecop_test.exe (Release, Win32, toolset v141_xp)
# into .local/bin, checks what a player gets for Windows XP and runs the tests in background mode
# and in several processes (tools/test.py).
#   pwsh -File tools/build.ps1 [-NoTest] [-Version <x.y.z>] [-Data <game folder>] [-Filter <part of a test name>] [-Changed]
#   -Changed runs only the cases the changes against origin/master can break (tools/testmap.py), and builds nothing
#   when they can break none.
param([switch]$NoTest, [string]$Version = "", [string]$Data = "", [string]$Filter = "", [switch]$Changed)
$ErrorActionPreference = "Stop"
# Throttled: the machine is used on the side. Child processes inherit the priority.
(Get-Process -Id $PID).PriorityClass = 'BelowNormal'
$repo = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot "machine.ps1")
if ($Changed -and -not $NoTest) {
	$map = @("-I", (Join-Path $PSScriptRoot "testmap.py"))
	$picked = if (Get-Command uv -ErrorAction SilentlyContinue) { uv run --no-project python @map } else { python @map }
	if ($LASTEXITCODE -ne 0) { throw "tools/testmap.py fehlgeschlagen" }
	if (-not $picked) { Write-Host "nothing changed that a test case covers: no build, no test"; exit 0 }
}
# Worktrees have no game data of their own: take the one of the main work tree.
if (-not $Data) {
	$Data = Join-Path $repo ".local/game"
	if (-not (Test-Path $Data)) { $Data = Join-Path (Get-MainWorktree $repo) ".local/game" }
}
$build = Join-Path $repo ".local/build-xp"
$bin = Join-Path $repo ".local/bin"

$configure = @()
if ($Version) { $configure += "-DFUTURECOP_VERSION=$Version" }
if ($configure -or -not (Test-Path (Join-Path $build "CMakeCache.txt"))) {
	cmake -S $repo -B $build -G "Visual Studio 17 2022" -A Win32 -T v141_xp @configure
	if ($LASTEXITCODE -ne 0) { throw "CMake-Konfiguration fehlgeschlagen" }
}
# At most two heavy builds at a time on this machine, across projects (playbook section 1).
$gate = [System.Threading.Semaphore]::new(2, 2, "re-build")
if (-not $gate.WaitOne(1800000)) { throw "nach 30 min noch zwei andere Builds: später erneut" }
try { cmake --build $build --config Release -- /m:4 /nologo /v:minimal /p:XPDeprecationWarning=false; $built = $LASTEXITCODE }
finally { $null = $gate.Release(); $gate.Dispose() }
if ($built -ne 0) { throw "Build fehlgeschlagen" }

New-Item -ItemType Directory -Force $bin | Out-Null
foreach ($exe in "app/Release/futurecop.exe", "launcher/Release/re-futurecop-launcher.exe", "app/Release/fcdump.exe", "setup/Release/re-futurecop-setup.exe", "tests/Release/futurecop_test.exe") {
	try { Copy-Item (Join-Path $build $exe) $bin -Force }
	catch { throw "$(Split-Path -Leaf $exe) läuft gerade und ist gesperrt: schließen, dann neu bauen" }
}
$xp = @("-I", (Join-Path $PSScriptRoot "xp_check.py")) + @("futurecop.exe", "re-futurecop-launcher.exe", "re-futurecop-setup.exe" | ForEach-Object { Join-Path $bin $_ })
# uv here, the plain python of the runner in CI.
if (Get-Command uv -ErrorAction SilentlyContinue) { uv run --no-project python @xp } else { python @xp }
if ($LASTEXITCODE -ne 0) { throw "XP-Prüfung fehlgeschlagen" }
Write-Host "gebaut: $bin/futurecop.exe, $bin/futurecop_test.exe"

if (-not $NoTest) {
	$env:FUTURECOP_BACKGROUND = "1"
	$tests = @("-I", (Join-Path $PSScriptRoot "test.py"), (Join-Path $bin "futurecop_test.exe"), $Data)
	if ($Filter) { $tests += $Filter }
	if ($Changed) { $tests += "--changed" }
	if (Get-Command uv -ErrorAction SilentlyContinue) { uv run --no-project python @tests } else { python @tests }
	if ($LASTEXITCODE -ne 0) { throw "futurecop_test fehlgeschlagen" }
}
