# OneKeyBackup TW PoC — keelungIT — MIT
# Restore imports the exact pre-F3 BCD snapshot, including display order/names.
param([switch]$Remove,[ValidateRange(0,2)][int]$BootWaitSeconds=0)
$ErrorActionPreference='Stop'
if(-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)){throw 'Administrator required'}
$root='D:\OneKeyBackup'
$statePath="$root\boot\f3-install-state.json"
$backupDir="$root\boot\bcd-backups"
New-Item $backupDir -ItemType Directory -Force|Out-Null
function Bcd([string[]]$Arguments){& bcdedit @Arguments;if($LASTEXITCODE -ne 0){throw "bcdedit failed ($LASTEXITCODE): $Arguments"}}
$stamp=Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$rollback="$backupDir\bcd-$stamp"
Bcd @('/export',$rollback)
if($Remove){
 if(-not(Test-Path $statePath)){throw 'No F3 install state; use the recorded BCD export for manual recovery'}
 $state=Get-Content $statePath -Raw|ConvertFrom-Json
 if(-not(Test-Path $state.BackupPath)){throw 'Original BCD snapshot missing'}
 Bcd @('/import',[string]$state.BackupPath,'/clean')
 Remove-Item $statePath
 "Restored BCD=$($state.BackupPath); pre-remove snapshot=$rollback"
 Bcd @('/enum','{bootmgr}','/v')
 return
}
$cfg=Get-Content "$root\config.ini"
$boot=($cfg|Where-Object{$_ -like 'BootId=*'}).Substring(7)
$ram=($cfg|Where-Object{$_ -like 'RamdiskId=*'}).Substring(10)
foreach($id in $boot,$ram){if($id -notmatch '^\{[0-9a-fA-F-]{36}\}$'){throw 'Invalid BCD identifier'}}
$original=$rollback
if(Test-Path $statePath){$old=Get-Content $statePath -Raw|ConvertFrom-Json;$original=[string]$old.BackupPath;if(-not(Test-Path $original)){throw 'Original F3 snapshot missing'}}
try {
 Bcd @('/set',$boot,'description','OneKeyBackup TW 一鍵還原')
 Bcd @('/set',$ram,'description','OneKeyBackup TW 一鍵還原')
 Bcd @('/set','{bootmgr}','custom:54000001',$boot)
 # F3 BIOS scan code 0x3D00; action 1 -> custom boot sequence object list.
 Bcd @('/set','{bootmgr}','customactions','0x000100003D000001','0x54000001')
 Bcd @('/set','{bootmgr}','custom:26000028','yes')
 # Standard policy deferred the input path on this VM; Legacy processes F3 early.
 Bcd @('/set','{default}','bootmenupolicy','Legacy')
 Bcd @('/set','{bootmgr}','displaybootmenu','no')
 Bcd @('/timeout',[string]$BootWaitSeconds)
 # Keep loader/device objects for customactions, hide recovery from displayorder.
 Bcd @('/displayorder',$boot,'/remove')
 @{Version=1;BackupPath=$original;LastApplyBackup=$rollback;BootId=$boot;RamdiskId=$ram;Timeout=$BootWaitSeconds;TimeTaipei=[TimeZoneInfo]::ConvertTimeBySystemTimeZoneId([DateTime]::UtcNow,'Taipei Standard Time').ToString('o')}|ConvertTo-Json|Set-Content $statePath -Encoding UTF8
} catch {
 & bcdedit /import $rollback /clean
 if($LASTEXITCODE){throw "BCD setup and rollback failed; restore manually from $rollback. $_"}
 throw
}
Bcd @('/enum','{bootmgr}','/v')
# No bootsequence and no task.ini is created. F3 boot itself never authorizes restore.
"F3 installed; BCD restore: .\05-f3.ps1 -Remove; original snapshot=$original"
