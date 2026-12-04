[CmdletBinding()]
param(
    [string]$EngineRoot = 'C:\Program Files\Epic Games\UE_5.8',
    [string]$ReportDirectory = 'C:\Users\user2\Desktop\CoverAssault',
    [switch]$SkipBuild
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$project = Join-Path $projectRoot 'Unreal10th_CoverAssault.uproject'
$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$validation = Join-Path $projectRoot 'Saved\Validation'
New-Item -ItemType Directory -Path $validation -Force | Out-Null

if (!$SkipBuild) {
    & (Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat') Unreal10th_CoverAssaultEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
    if ($LASTEXITCODE -ne 0) { throw 'Editor build failed' }
}

# These overrides affect only test processes, preserving the user's editor MCP setup.
$shared = @('-unattended', '-nullrhi', '-nosound', '-nop4', '-stdout',
    '-FullStdOutLogOutput', '-DisablePlugins=AllToolsets,ModelContextProtocol')

$assetLog = Join-Path $validation 'FoundationAssetReload.log'
$assetScript = Join-Path $PSScriptRoot 'Editor\ValidateFoundationAssets.py'
& $editor $project @shared '-EnablePlugins=PythonScriptPlugin' '-run=pythonscript' "-Script=$assetScript" *> $assetLog
if ($LASTEXITCODE -ne 0) { throw "Asset reload check failed: $assetLog" }

$unitLog = Join-Path $validation 'FoundationUnitTests.log'
$reportRoot = Join-Path $projectRoot 'Saved\Automation\Foundation'
& $editor $project @shared '-ExecCmds=Automation RunTests CoverAssault.Foundation.Lives' '-TestExit=Automation Test Queue Empty' "-ReportExportPath=$reportRoot" *> $unitLog
if ($LASTEXITCODE -ne 0) { throw "Life tests failed: $unitLog" }
$report = Get-Content -LiteralPath (Join-Path $reportRoot 'index.json') -Raw | ConvertFrom-Json
if ($report.failed -ne 0 -or $report.succeeded -ne 3) { throw 'Unexpected life test report' }

$smokeLog = Join-Path $validation 'FoundationSmoke.log'
& $editor $project '/Game/CoverAssault/Maps/L_Prototype' @shared '-game' '-RenderOffscreen' '-FoundationSmoke' *> $smokeLog
if ($LASTEXITCODE -ne 0 -or !(Select-String -LiteralPath $smokeLog -SimpleMatch 'COVERASSAULT_SMOKE_RESULT=PASSED')) {
    throw "Runtime integration check failed: $smokeLog"
}
Write-Output 'Foundation checks passed. See Saved/Validation and Saved/Automation/Foundation.'

# Store review copies in the user-requested documentation folder.
$review = Join-Path $ReportDirectory 'Validation\Phase1'
New-Item -ItemType Directory -Path $review -Force | Out-Null
foreach ($name in @('FoundationAssetReload.json', 'FoundationAssetReload.log', 'FoundationUnitTests.log', 'FoundationSmoke.log')) {
    Copy-Item -LiteralPath (Join-Path $validation $name) -Destination (Join-Path $review $name) -Force
}
Copy-Item -LiteralPath (Join-Path $projectRoot 'Saved\FoundationSmoke.txt') -Destination (Join-Path $review 'FoundationSmoke.txt') -Force
Copy-Item -LiteralPath (Join-Path $reportRoot 'index.json') -Destination (Join-Path $review 'AutomationReport.json') -Force
