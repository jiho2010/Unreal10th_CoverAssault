[CmdletBinding()]
param([string]$EngineRoot='C:\Program Files\Epic Games\UE_5.8',[Parameter(Mandatory=$true)][string]$ReportDirectory)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$review=Join-Path $ReportDirectory 'Validation\MainMapCombat'
if(Test-Path -LiteralPath $review){throw 'Use a fresh report directory'}
New-Item -ItemType Directory -Path $review -Force | Out-Null
$result=Join-Path $review 'PIE.json'
$editorArgs=@(('"'+(Join-Path $root 'Unreal10th_CoverAssault.uproject')+'"'),'-nullrhi','-culture=en','-unattended','-nosound','-nop4',
 '-DisablePlugins=AllToolsets,ModelContextProtocol','-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities',
 ('-ExecutePythonScript="'+(Join-Path $PSScriptRoot 'Editor\TestMainMapCombat.py')+'"'),('-MainMapCombatReport="'+$result+'"'),('-abslog="'+(Join-Path $review 'PIE.log')+'"'))
$process=Start-Process -FilePath (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList $editorArgs -WindowStyle Hidden -PassThru
$clock=[Diagnostics.Stopwatch]::StartNew()
while(!$process.WaitForExit(1000)){if($clock.Elapsed.TotalSeconds -gt 210){throw 'MainMap combat watchdog exceeded; inspect log before closing process'}}
if(-not(Test-Path -LiteralPath $result)){throw 'Combat editor did not produce a report'}
$r=Get-Content -LiteralPath $result -Raw | ConvertFrom-Json
if(-not $r.success -or $r.failed -ne 0){throw 'MainMap combat validation failed; inspect PIE.json'}
Write-Output "MainMap combat: $($r.passed) checks passed; saved map unchanged."
