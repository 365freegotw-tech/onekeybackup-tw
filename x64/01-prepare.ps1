# OneKeyBackup TW PoC — keelungIT — MIT
# 只可在已 reset base 的可拋棄測試 VM 內以系統管理員執行。
param([switch]$DisposableVm,[int]$DataGiB=38)
$ErrorActionPreference='Stop'
if(-not $DisposableVm){throw 'Requires -DisposableVm; destructive partition operations are restricted to this PoC VM.'}
if(-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)){throw 'Administrator required'}
Set-TimeZone -Id 'Taipei Standard Time'
Start-Transcript C:\test\okb-prepare.log -Force
function Native([string]$Exe,[string[]]$Arguments){ & $Exe @Arguments; if($LASTEXITCODE -ne 0){throw "$Exe exited $LASTEXITCODE"} }
# 每輪測試停用 Windows Update。僅限 VM，不下載或安裝任何更新。
New-Item HKLM:\SOFTWARE\Policies\Microsoft\Windows\WindowsUpdate\AU -Force|Out-Null
New-ItemProperty HKLM:\SOFTWARE\Policies\Microsoft\Windows\WindowsUpdate\AU -Name NoAutoUpdate -Value 1 -PropertyType DWord -Force|Out-Null
foreach($s in 'wuauserv','UsoSvc','BITS'){Stop-Service $s -Force -ErrorAction SilentlyContinue; Set-Service $s -StartupType Disabled -ErrorAction SilentlyContinue}
Get-Service wuauserv,UsoSvc,BITS|Select Name,Status,StartType|Format-Table
if(-not (Confirm-SecureBootUEFI)){throw 'Secure Boot must remain ON'}
if(-not [Environment]::Is64BitOperatingSystem){throw 'x64 only'}
$c=Get-Partition -DriveLetter C
if((Get-Disk -Number $c.DiskNumber).PartitionStyle -ne 'GPT'){throw 'GPT required'}
if((Get-Volume -DriveLetter C).FileSystem -ne 'NTFS'){throw 'NTFS required'}
$bl=Get-BitLockerVolume -MountPoint C:
if($bl.VolumeStatus -ne 'FullyDecrypted'){throw 'BitLocker unsupported in this PoC; do not disable it automatically'}
$before=& reagentc /info
$before|Tee-Object C:\test\okb-reagent-before.txt
if(($before -join "`n") -notmatch 'Enabled'){throw 'Original WinRE must be Enabled'}
Get-Partition|Select DiskNumber,PartitionNumber,Guid,GptType,DriveLetter,Offset,Size|ConvertTo-Json|Set-Content C:\test\okb-partitions-base.json -Encoding UTF8
# D 可能被虛擬光碟占用；只搬移光碟代號，不動其他資料槽。
$dvd=Get-CimInstance Win32_Volume -Filter "DriveLetter='D:'"
if($dvd -and $dvd.DriveType -eq 5){Set-CimInstance -InputObject $dvd -Property @{DriveLetter='Z:'}|Out-Null}
if(Get-Volume -DriveLetter D -ErrorAction SilentlyContinue){throw 'Unexpected pre-existing D; inspect base layout first'}
$target=$c.Size-$DataGiB*1GB
$limit=Get-PartitionSupportedSize -DriveLetter C
if($target -lt $limit.SizeMin){throw "Requested D leaves C below shrink minimum: target=$target min=$($limit.SizeMin)"}
Resize-Partition -DriveLetter C -Size $target -Confirm:$false
$c=Get-Partition -DriveLetter C
$d=New-Partition -DiskNumber $c.DiskNumber -Offset ($c.Offset+$c.Size) -Size ($DataGiB*1GB) -DriveLetter D
$d|Format-Volume -FileSystem NTFS -NewFileSystemLabel OKBData -Confirm:$false|Out-Null
$root='D:\OneKeyBackup'
foreach($p in $root,"$root\boot","$root\logs","$root\results","$root\scratch","$root\manifests"){New-Item $p -ItemType Directory -Force|Out-Null}
'OneKeyBackup TW PoC store v1'|Set-Content "$root\store.marker" -Encoding ASCII
'Only a disposable VM may enable fault injection.'|Set-Content "$root\poc-disposable.marker" -Encoding ASCII
# 原版 WinRE 只掛載路徑供讀取，從未 reagentc /disable 或 /setreimage。
$re=(Get-Partition -DiskNumber $c.DiskNumber|Where-Object GptType -match '^\{?de94bba4-06d1-4d40-a16a-bfd50179d6ac\}?$')
if(@($re).Count -ne 1){throw 'Expected exactly one recovery partition'}
$mount='C:\test\okb-recovery-mount\'
New-Item $mount -ItemType Directory -Force|Out-Null
Add-PartitionAccessPath -DiskNumber $re.DiskNumber -PartitionNumber $re.PartitionNumber -AccessPath $mount
try {
 $orig=Join-Path $mount 'Recovery\WindowsRE\winre.wim'
 $hash=Get-FileHash $orig -Algorithm SHA256
 $hash|Select Hash|ConvertTo-Json|Set-Content "$root\manifests\original-winre-hash.json" -Encoding UTF8
 Copy-Item $orig "$root\boot\okb.wim"
 (Get-Item "$root\boot\okb.wim" -Force).Attributes=[IO.FileAttributes]::Normal
 $sdi=Join-Path $mount 'Recovery\WindowsRE\boot.sdi'
 if(-not(Test-Path $sdi)){$sdi='C:\Windows\Boot\DVD\PCAT\boot.sdi'}
 Copy-Item $sdi "$root\boot\boot.sdi"
} finally {Remove-PartitionAccessPath -DiskNumber $re.DiskNumber -PartitionNumber $re.PartitionNumber -AccessPath $mount}
Remove-Item $mount
Copy-Item C:\test\okb-offline.exe "$root\boot\okb-offline.exe"
$m='C:\test\okb-wim-mount'
New-Item $m -ItemType Directory -Force|Out-Null
Native dism @('/Mount-Image',"/ImageFile:$root\boot\okb.wim",'/Index:1',"/MountDir:$m",'/English')
$mounted=$true
try {
 New-Item "$m\OKB" -ItemType Directory -Force|Out-Null
 Copy-Item "$root\boot\okb-offline.exe" "$m\OKB\okb-offline.exe"
 Copy-Item C:\test\start-okb.cmd "$m\OKB\start-okb.cmd"
 # 介面字型為選用檔：缺少或複製失敗時改用系統字型，不影響安裝。
 foreach($font in 'C:\test\ui-font.ttf',(Join-Path $PSScriptRoot 'ui-font.ttf'),(Join-Path $PSScriptRoot '..\gui\ui-font.ttf')){if(Test-Path $font){try{Copy-Item $font "$m\OKB\ui-font.ttf"}catch{Write-Host '介面字型未加入，將使用系統字型。'};break}}
 Copy-Item C:\test\winpeshl.ini "$m\Windows\System32\winpeshl.ini" -Force
 Native dism @("/Image:$m",'/Get-Packages','/English')
 Native dism @('/Unmount-Image',"/MountDir:$m",'/Commit','/CheckIntegrity','/English')
 $mounted=$false
} finally {if($mounted){& dism /Unmount-Image "/MountDir:$m" /Discard /English}}
Remove-Item $m
Native bcdedit @('/export',"$root\boot\bcd-before")
function NewBcd([string[]]$BcdArgs){$s=& bcdedit @BcdArgs;if($LASTEXITCODE){throw ($s -join "`n")};$g=[regex]::Match(($s -join ' '),'\{[0-9a-fA-F-]{36}\}').Value;if(-not $g){throw 'BCD new id not found'};$g}
$ram=NewBcd @('/create','/d','OneKeyBackup TW 一鍵還原','/device')
Native bcdedit @('/set',$ram,'ramdisksdidevice','partition=D:')
Native bcdedit @('/set',$ram,'ramdisksdipath','\OneKeyBackup\boot\boot.sdi')
$boot=NewBcd @('/create','/d','OneKeyBackup TW 一鍵還原','/application','osloader')
foreach($name in 'device','osdevice'){Native bcdedit @('/set',$boot,$name,"ramdisk=[D:]\OneKeyBackup\boot\okb.wim,$ram")}
Native bcdedit @('/set',$boot,'path','\windows\system32\boot\winload.efi')
Native bcdedit @('/set',$boot,'systemroot','\windows')
Native bcdedit @('/set',$boot,'inherit','{bootloadersettings}')
Native bcdedit @('/set',$boot,'winpe','yes')
Native bcdedit @('/set',$boot,'detecthal','yes')
Native bcdedit @('/set',$boot,'recoveryenabled','no')
Native bcdedit @('/set',$boot,'locale','zh-TW')
@("[OKB]","SystemGuid=$($c.Guid)","DataGuid=$($d.Guid)","BootId=$boot","RamdiskId=$ram")|Set-Content "$root\config.ini" -Encoding ASCII
# Install hidden F3 entry after config.ini exists; helper exports a rollback snapshot.
& (Join-Path $PSScriptRoot '05-f3.ps1')
Native bcdedit @('/enum','all','/v')
Native reagentc @('/info')
Get-Partition|Select DiskNumber,PartitionNumber,Guid,GptType,DriveLetter,Offset,Size|ConvertTo-Json|Set-Content "$root\manifests\partitions-prepared.json" -Encoding UTF8
Get-Volume C,D|Select DriveLetter,FileSystem,Size,SizeRemaining|ConvertTo-Json|Set-Content "$root\manifests\capacity-prepared.json" -Encoding UTF8
(Get-FileHash "$root\boot\okb.wim").Hash
(Get-FileHash "$root\boot\okb-offline.exe").Hash
Copy-Item C:\test\06-show-results.ps1 "$root\06-show-results.ps1"
$who=[Security.Principal.WindowsIdentity]::GetCurrent().Name
$trigger=New-ScheduledTaskTrigger -AtLogOn
$principal=New-ScheduledTaskPrincipal -UserId $who -LogonType Interactive -RunLevel Highest
$action=New-ScheduledTaskAction -Execute 'powershell.exe' -Argument '-NoLogo -NoProfile -ExecutionPolicy Bypass -File D:\OneKeyBackup\06-show-results.ps1'
Register-ScheduledTask -TaskName OKB-PoC-ShowResult -Trigger $trigger -Principal $principal -Action $action -Force|Out-Null
'PREPARED' 
Stop-Transcript
