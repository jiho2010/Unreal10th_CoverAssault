[CmdletBinding()]
param(
    [string]$EngineRoot = 'C:\Program Files\Epic Games\UE_5.8',
    [string]$ReportDirectory = 'C:\Users\user2\Desktop\CoverAssault',
    [switch]$SkipBuild
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$project = Join-Path $root 'Unreal10th_CoverAssault.uproject'
$review = Join-Path $ReportDirectory 'Validation\DroneHealth'
New-Item -ItemType Directory -Path $review -Force | Out-Null
if (!$SkipBuild) {
    & (Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat') Unreal10th_CoverAssaultEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
    if ($LASTEXITCODE -ne 0) { throw 'Drone health build failed' }
}
$unitRoot = Join-Path $root 'Saved\Automation\DroneHealth'
$unitArgs = @($project, '-unattended', '-nullrhi', '-nosound', '-nop4', '-stdout', '-FullStdOutLogOutput',
    '-DisablePlugins=AllToolsets,ModelContextProtocol', '-ExecCmds=Automation RunTests CoverAssault.Enemy.Health',
    '-TestExit=Automation Test Queue Empty', "-ReportExportPath=$unitRoot")
& (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') @unitArgs *> (Join-Path $review 'UnitTests.log')
if ($LASTEXITCODE -ne 0) { throw 'Spawner unit process failed' }
$units = Get-Content -LiteralPath (Join-Path $unitRoot 'index.json') -Raw | ConvertFrom-Json
Copy-Item -LiteralPath (Join-Path $unitRoot 'index.json') -Destination (Join-Path $review 'AutomationReport.json') -Force
if ($units.failed -ne 0 -or $units.succeeded -ne 2 -or $units.succeededWithWarnings -ne 0) { throw 'Expected two warning-free health unit tests' }
Write-Output 'Drone health automation: 2 passed.'
$script = Join-Path $PSScriptRoot 'Editor\TestDroneHealth.py'
$resultFile = Join-Path $review 'DroneHealth.json'
if (Test-Path -LiteralPath $resultFile) { throw 'Use a fresh report directory to avoid stale results' }
$editorArgs = @(('"' + $project + '"'), '-NullRHI', '-unattended', '-NoSplash', '-nosound', '-nop4',
    '-DisablePlugins=AllToolsets,ModelContextProtocol', '-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities',
    ('-ExecutePythonScript="' + $script + '"'), ('-CADroneHealthReport="' + $resultFile + '"'),
    ('-abslog="' + (Join-Path $review 'Editor.log') + '"'))
$process = Start-Process -FilePath (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList $editorArgs -WindowStyle Hidden -PassThru
$clock = [Diagnostics.Stopwatch]::StartNew()
while (!$process.WaitForExit(1000)) {
    if ($clock.Elapsed.TotalSeconds -gt 180) { throw 'Drone editor exceeded its watchdog; inspect Editor.log before closing it' }
}
if (-not (Test-Path -LiteralPath $resultFile)) { throw 'Drone editor produced no test report' }
$result = Get-Content -LiteralPath $resultFile -Raw | ConvertFrom-Json
if (-not $result.success -or $result.failed -ne 0) { throw 'Drone health PIE checks failed; see DroneHealth.json' }
Write-Output "Drone health PIE: $($result.passed) checks passed. Test level was not saved."
