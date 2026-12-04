# Frontend logon task only. Does not modify the engine task or BCD.
param([Parameter(Mandatory=$true)][string]$Launcher)
$ErrorActionPreference='Stop'
if(-not(Test-Path $Launcher)){throw 'Frontend launcher missing'}
$user=[Security.Principal.WindowsIdentity]::GetCurrent().Name
$service=New-Object -ComObject Schedule.Service
$service.Connect()
$task=$service.NewTask(0)
$task.RegistrationInfo.Description='OneKeyBackup TW 視窗版：登入後顯示上次作業結果。'
$task.Principal.UserId=$user
$task.Principal.LogonType=3
$task.Principal.RunLevel=1
$task.Settings.Enabled=$true
$task.Settings.DisallowStartIfOnBatteries=$false
$task.Settings.StopIfGoingOnBatteries=$false
$task.Settings.ExecutionTimeLimit='PT0S'
$trigger=$task.Triggers.Create(9)
$trigger.UserId=$user
$trigger.Enabled=$true
$trigger.Delay='PT8S'
$action=$task.Actions.Create(0)
$action.Path=$Launcher
$service.GetFolder('\').RegisterTaskDefinition('OneKeyBackupTW-GUI',$task,6,$user,$null,3,$null)|Out-Null
