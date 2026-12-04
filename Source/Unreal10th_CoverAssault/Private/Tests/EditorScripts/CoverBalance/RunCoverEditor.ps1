param([string]$Script='AuditCoverAndRecoil')
$stage='C:\Users\user2\Desktop\CoverAssault\Validation\Balance\COVER-HP-HALF-01'
$scriptRoot='C:\ChoeJiho\UnrealProjects\Unreal10th_CoverAssault\Source\Unreal10th_CoverAssault\Private\Tests\EditorScripts\CoverBalance'
$hpArgs=@('"C:\ChoeJiho\UnrealProjects\Unreal10th_CoverAssault\Unreal10th_CoverAssault.uproject"','/Engine/Maps/Entry','-nullrhi','-ddc=InstalledNoZenLocalFallback','-culture=en','-unattended','-nosound','-nop4','-SCCProvider=None','-DisablePlugins=AllToolsets,ModelContextProtocol','-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities,GameFeatures,DataValidation,AssetReferenceRestrictions',('-ExecutePythonScript="'+$scriptRoot+'\'+$Script+'.py"'),('-abslog="'+$stage+'\'+$Script+'.log"'))
$hpProcess=Start-Process -FilePath 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' -ArgumentList $hpArgs -WindowStyle Hidden -PassThru
$hpProcess.WaitForExit()
Write-Output ($Script+' exit: '+$hpProcess.ExitCode)

