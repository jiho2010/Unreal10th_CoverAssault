[CmdletBinding()]
param(
    [string]$EngineRoot = 'C:\Program Files\Epic Games\UE_5.8',
    [string]$ReportDirectory = 'C:\Users\user2\Desktop\CoverAssault',
    [switch]$SkipBuild
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$project = Join-Path $root 'Unreal10th_CoverAssault.uproject'
$review = Join-Path $ReportDirectory 'Validation\MovePoint'
New-Item -ItemType Directory -Path $review -Force | Out-Null
if (!$SkipBuild) {
    & (Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat') Unreal10th_CoverAssaultEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
    if ($LASTEXITCODE -ne 0) { throw 'Move point build failed' }
}
$automation = Join-Path $root 'Saved\Automation\MovePoint'
$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$arguments = @($project, '-unattended', '-nullrhi', '-nosound', '-nop4', '-stdout',
    '-FullStdOutLogOutput', '-DisablePlugins=AllToolsets,ModelContextProtocol',
    '-ExecCmds=Automation RunTests CoverAssault.Enemy.MovePoint',
    '-TestExit=Automation Test Queue Empty', "-ReportExportPath=$automation")
& $editor @arguments *> (Join-Path $review 'MovePointTests.log')
if ($LASTEXITCODE -ne 0) { throw 'Move point automation process failed' }
$report = Get-Content -LiteralPath (Join-Path $automation 'index.json') -Raw | ConvertFrom-Json
if ($report.failed -ne 0 -or $report.succeeded -ne 3) { throw 'Expected three passing move point tests' }
Copy-Item -LiteralPath (Join-Path $automation 'index.json') -Destination (Join-Path $review 'AutomationReport.json') -Force
Write-Output 'Move point automation: 3 passed, 0 failed.'
