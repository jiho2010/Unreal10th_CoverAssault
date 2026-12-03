[CmdletBinding()]
param(
    [string]$EngineRoot = 'C:\Program Files\Epic Games\UE_5.8',
    [string]$ReportDirectory = 'C:\Users\user2\Desktop\CoverAssault'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$review = Join-Path $ReportDirectory 'Validation\MainMapWalls'
New-Item -ItemType Directory -Path $review -Force | Out-Null
$resultFile = Join-Path $review 'MainMapWalls.json'
if (Test-Path -LiteralPath $resultFile) { throw 'Use a fresh report directory' }
$argsList = @((Join-Path $root 'Unreal10th_CoverAssault.uproject'), '-unattended', '-nullrhi', '-nosound', '-nop4',
    '-DisablePlugins=AllToolsets,ModelContextProtocol', '-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities',
    '-run=pythonscript', ('-script=' + (Join-Path $PSScriptRoot 'Editor\ValidateMainMapWalls.py')),
    ('-CAMainMapWallsReport=' + $resultFile), ('-abslog=' + (Join-Path $review 'Editor.log')))
& (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') @argsList *> (Join-Path $review 'Runner.log')
$result = Get-Content -LiteralPath $resultFile -Raw | ConvertFrom-Json
if (-not $result.success) { throw 'Integrated wall map validation failed' }
Write-Output "MainMap reloaded: $($result.walls_passed) walls and $($result.environment_passed) environment actors passed; $($result.pending_original_actor_tags.Count) pending. Map was not saved by validation."
