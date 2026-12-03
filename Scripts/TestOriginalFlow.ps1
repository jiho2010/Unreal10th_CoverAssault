[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$ReportDirectory,[string]$EngineRoot='C:\Program Files\Epic Games\UE_5.8')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$review=Join-Path $ReportDirectory 'Validation\OriginalFlow'
if(Test-Path -LiteralPath $review){throw 'Use fresh report directory'}
New-Item -ItemType Directory -Path $review -Force | Out-Null
$result=Join-Path $review 'PIE.json'
$editorArgs=@(('"'+(Join-Path $root 'Unreal10th_CoverAssault.uproject')+'"'),'-nullrhi','-culture=en','-unattended','-nosound','-nop4','-DisablePlugins=AllToolsets,ModelContextProtocol','-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities',('-ExecutePythonScript="'+(Join-Path $PSScriptRoot 'Editor\TestOriginalFlow.py')+'"'),('-OriginalFlowReport="'+$result+'"'),('-abslog="'+(Join-Path $review 'PIE.log')+'"'))
$process=Start-Process -FilePath (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList $editorArgs -WindowStyle Hidden -PassThru
$clock=[Diagnostics.Stopwatch]::StartNew()
while(!$process.WaitForExit(1000)){if($clock.Elapsed.TotalSeconds -gt 160){throw 'Original flow watchdog exceeded'}}
$r=Get-Content -LiteralPath $result -Raw | ConvertFrom-Json
if(-not $r.success){throw 'Original flow checks failed; inspect PIE.json'}
Write-Output "Original flow: $($r.passed) checks passed."
