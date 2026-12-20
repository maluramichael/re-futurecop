# Builds futurecop.exe, the launcher, the setup, fcdump.exe and futurecop_test.exe (Release, Win32, toolset v141_xp)
# into .local/bin, checks what a player gets for Windows XP and runs the tests in background mode.
#   pwsh -File tools/build.ps1 [-NoTest] [-Version <x.y.z>] [-Data <game folder>] [-Filter <part of a test name>]
param([switch]$NoTest, [string]$Version = "", [string]$Data = "", [string]$Filter = "")
$ErrorActionPreference = "Stop"
# Throttled: the machine is used on the side. Child processes inherit the priority.
(Get-Process -Id $PID).PriorityClass = 'BelowNormal'
$repo = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot "machine.ps1")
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
foreach ($exe in "app/Release/futurecop.exe", "app/Release/re-futurecop-launcher.exe", "app/Release/fcdump.exe", "setup/Release/re-futurecop-setup.exe", "tests/Release/futurecop_test.exe") {
	try { Copy-Item (Join-Path $build $exe) $bin -Force }
	catch { throw "$(Split-Path -Leaf $exe) läuft gerade und ist gesperrt: schließen, dann neu bauen" }
}
# uv here, the plain python of the runner in CI.
$python = if (Get-Command uv -ErrorAction SilentlyContinue) { "uv", "run", "--no-project", "python" } else { , "python" }
$rest = @($python | Select-Object -Skip 1)
& $python[0] @rest -I (Join-Path $PSScriptRoot "xp_check.py") (Join-Path $bin "futurecop.exe") (Join-Path $bin "re-futurecop-launcher.exe") (Join-Path $bin "re-futurecop-setup.exe")
if ($LASTEXITCODE -ne 0) { throw "XP-Prüfung fehlgeschlagen" }
Write-Host "gebaut: $bin/futurecop.exe, $bin/futurecop_test.exe"

if (-not $NoTest) {
	$env:FUTURECOP_BACKGROUND = "1"
	if (-not $env:FUTURECOP_TEST_TIMEOUT_S) { $env:FUTURECOP_TEST_TIMEOUT_S = "300" }
	if ($Filter) { & (Join-Path $bin "futurecop_test.exe") $Data $Filter }
	else { & (Join-Path $bin "futurecop_test.exe") $Data }
	if ($LASTEXITCODE -ne 0) { throw "futurecop_test fehlgeschlagen" }
}
