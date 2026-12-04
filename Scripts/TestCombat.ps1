[CmdletBinding()]
param(
    [string]$EngineRoot = 'C:\Program Files\Epic Games\UE_5.8',
    [string]$ReportDirectory = 'C:\Users\user2\Desktop\CoverAssault',
    [switch]$SkipBuild,
    [switch]$SkipFoundation
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$project = Join-Path $projectRoot 'Unreal10th_CoverAssault.uproject'
$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$validation = Join-Path $projectRoot 'Saved\Validation'
New-Item -ItemType Directory -Path $validation -Force | Out-Null
if (!$SkipBuild) {
    & (Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat') Unreal10th_CoverAssaultEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
    if ($LASTEXITCODE -ne 0) { throw 'Combat build failed' }
}
$shared = @('-unattended','-nullrhi','-nosound','-nop4','-stdout','-FullStdOutLogOutput','-DisablePlugins=AllToolsets,ModelContextProtocol')
$assetLog = Join-Path $validation 'CombatAssetReload.log'
& $editor $project @shared '-EnablePlugins=PythonScriptPlugin' '-run=pythonscript' "-Script=$PSScriptRoot\Editor\ValidateCombatAssets.py" *> $assetLog
if ($LASTEXITCODE -ne 0) { throw "Combat asset check failed: $assetLog" }
$combatLog = Join-Path $validation 'CombatSmoke.log'
& $editor $project '/Game/CoverAssault/Maps/L_Prototype' @shared '-game' '-RenderOffscreen' '-CombatSmoke' *> $combatLog
if ($LASTEXITCODE -ne 0 -or !(Select-String -LiteralPath $combatLog -SimpleMatch 'COVERASSAULT_COMBAT_RESULT=PASSED')) { throw "Combat integration failed: $combatLog" }
if (!$SkipFoundation) {
    & (Join-Path $PSScriptRoot 'TestFoundation.ps1') -EngineRoot $EngineRoot -ReportDirectory $ReportDirectory -SkipBuild
    if (!$?) { throw 'Foundation regression failed' }
}
$review = Join-Path $ReportDirectory 'Validation\Phase2'
New-Item -ItemType Directory -Path $review -Force | Out-Null
foreach ($name in @('CombatBuild.log','CombatAssetReload.json','CombatAssetReload.log','CombatSmoke.log')) {
    $path = Join-Path $validation $name
    if (Test-Path -LiteralPath $path) { Copy-Item -LiteralPath $path -Destination (Join-Path $review $name) -Force }
}
Copy-Item -LiteralPath (Join-Path $projectRoot 'Saved\CombatSmoke.txt') -Destination (Join-Path $review 'CombatSmoke.txt') -Force
Write-Output 'Combat and requested regression checks passed.'
