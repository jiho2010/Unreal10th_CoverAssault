[CmdletBinding()]
param([string]$EngineRoot='C:\Program Files\Epic Games\UE_5.8', [string]$ReportDirectory='C:\Users\user2\Desktop\CoverAssault')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$review=Join-Path $ReportDirectory 'Validation\MainMapCovers'
New-Item -ItemType Directory -Path $review -Force | Out-Null
$resultFile=Join-Path $review 'Reload.json'
if (Test-Path -LiteralPath $resultFile) {throw 'Use a fresh report directory'}
$argsList=@((Join-Path $root 'Unreal10th_CoverAssault.uproject'),'-unattended','-nullrhi','-nosound','-nop4',
 '-DisablePlugins=AllToolsets,ModelContextProtocol','-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities','-run=pythonscript',
 ('-script='+(Join-Path $PSScriptRoot 'Editor\ValidateMainMapCovers.py')),('-CAMainMapCoversReport='+$resultFile),('-abslog='+(Join-Path $review 'Reload.log')))
& (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') @argsList *> (Join-Path $review 'ReloadRunner.log')
$r=Get-Content -LiteralPath $resultFile -Raw | ConvertFrom-Json
if (-not $r.success) {throw 'Cover reload validation failed'}
& (Join-Path $PSScriptRoot 'TestMainMapWalls.ps1') -EngineRoot $EngineRoot -ReportDirectory $ReportDirectory
if (!$?) {throw 'Walls/environment regression failed'}
$pie=Join-Path $review 'PIE.json'
$editorArgs=@(('"'+(Join-Path $root 'Unreal10th_CoverAssault.uproject')+'"'),'-nullrhi','-unattended','-nosound','-nop4',
 '-DisablePlugins=AllToolsets,ModelContextProtocol','-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities',
 ('-ExecutePythonScript="'+(Join-Path $PSScriptRoot 'Editor\TestMainMapCovers.py')+'"'),('-CAMainMapCoversPIEReport="'+$pie+'"'),('-abslog="'+(Join-Path $review 'PIE.log')+'"'))
$process=Start-Process -FilePath (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList $editorArgs -WindowStyle Hidden -PassThru
$clock=[Diagnostics.Stopwatch]::StartNew()
while (!$process.WaitForExit(1000)) {if ($clock.Elapsed.TotalSeconds -gt 200) {throw 'Cover PIE watchdog exceeded; inspect log'}}
$r=Get-Content -LiteralPath $pie -Raw | ConvertFrom-Json
if (-not $r.success -or $r.failed -ne 0) {throw 'MainMap cover PIE failed'}
Write-Output "MainMap covers: three reloaded, $($r.passed) actual map PIE checks passed."
