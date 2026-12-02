[CmdletBinding()]
param([string]$EngineRoot='C:\Program Files\Epic Games\UE_5.8',[string]$ReportDirectory='C:\Users\user2\Desktop\CoverAssault')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$review=Join-Path $ReportDirectory 'Validation\MainMapMovePoints'
New-Item -ItemType Directory -Path $review -Force | Out-Null
$resultFile=Join-Path $review 'Reload.json'
if (Test-Path -LiteralPath $resultFile) {throw 'Use a fresh report directory'}
$argsList=@((Join-Path $root 'Unreal10th_CoverAssault.uproject'),'-unattended','-nullrhi','-nosound','-nop4',
 '-DisablePlugins=AllToolsets,ModelContextProtocol','-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities','-run=pythonscript',
 ('-script='+(Join-Path $PSScriptRoot 'Editor\ValidateMainMapMovePoints.py')),('-CAMainMapMovePointsReport='+$resultFile),('-abslog='+(Join-Path $review 'Reload.log')))
& (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') @argsList *> (Join-Path $review 'ReloadRunner.log')
$r=Get-Content -LiteralPath $resultFile -Raw | ConvertFrom-Json
if (-not $r.success) {throw 'Move point map reload failed'}
Write-Output "MainMap reload: $($r.points.Count) points; $($r.existing_actors_preserved) existing actors preserved."
$pie=Join-Path $review 'PIE.json'
$editorArgs=@(('"'+(Join-Path $root 'Unreal10th_CoverAssault.uproject')+'"'),'-nullrhi','-unattended','-nosound','-nop4',
 '-DisablePlugins=AllToolsets,ModelContextProtocol','-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities',
 ('-ExecutePythonScript="'+(Join-Path $PSScriptRoot 'Editor\TestMainMapMovePoints.py')+'"'),('-CAMainMapMovePointsPIEReport="'+$pie+'"'),('-abslog="'+(Join-Path $review 'PIE.log')+'"'))
$process=Start-Process -FilePath (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList $editorArgs -WindowStyle Hidden -PassThru
$clock=[Diagnostics.Stopwatch]::StartNew()
while (!$process.WaitForExit(1000)) {if ($clock.Elapsed.TotalSeconds -gt 180) {throw 'Point PIE watchdog exceeded'}}
$r=Get-Content -LiteralPath $pie -Raw | ConvertFrom-Json
if (-not $r.success -or $r.failed -ne 0) {throw 'Move point runtime validation failed'}
Write-Output "MainMap point PIE: $($r.passed) checks passed; no manager or drones spawned."
