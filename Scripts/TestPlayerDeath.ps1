[CmdletBinding()]
param([string]$EngineRoot='C:\Program Files\Epic Games\UE_5.8',[Parameter(Mandatory=$true)][string]$ReportDirectory)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$review=Join-Path $ReportDirectory 'Validation\PlayerDeath'
if(Test-Path -LiteralPath $review){throw 'Use fresh report directory'}
New-Item -ItemType Directory -Path $review -Force | Out-Null
$result=Join-Path $review 'PIE.json'
$editorArgs=@(('"'+(Join-Path $root 'Unreal10th_CoverAssault.uproject')+'"'),'-nullrhi','-unattended','-nosound','-nop4','-DisablePlugins=AllToolsets,ModelContextProtocol','-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities',('-ExecutePythonScript="'+(Join-Path $PSScriptRoot 'Editor\TestPlayerDeath.py')+'"'),('-CAPlayerDeathReport="'+$result+'"'),('-abslog="'+(Join-Path $review 'PIE.log')+'"'))
$process=Start-Process -FilePath (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList $editorArgs -WindowStyle Hidden -PassThru
$clock=[Diagnostics.Stopwatch]::StartNew()
while(!$process.WaitForExit(1000)){if($clock.Elapsed.TotalSeconds -gt 160){throw 'Death PIE watchdog exceeded; inspect log'}}
if(-not(Test-Path -LiteralPath $result)){throw 'Death PIE report missing'}
$r=Get-Content -LiteralPath $result -Raw | ConvertFrom-Json
if(-not $r.success){throw 'Death PIE validation failed; inspect PIE.json'}
Write-Output "Player death PIE: $($r.passed) checks passed."
