# OneKeyBackup TW PoC — keelungIT — MIT
# 只可在已 reset base 的可拋棄測試 VM 內以系統管理員執行。
$ErrorActionPreference='Stop'
if(-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)){throw 'Administrator required'}
$local='C:\ProgramData\OneKeyBackup'
New-Item $local -ItemType Directory -Force|Out-Null
Copy-Item (Join-Path $PSScriptRoot '*') $local -Force
Start-Transcript "$local\okb-prepare.log" -Force
function Native([string]$Exe,[string[]]$Arguments){ & $Exe @Arguments; if($LASTEXITCODE -ne 0){throw "$Exe exited $LASTEXITCODE"} }
if(-not [Environment]::Is64BitOperatingSystem){throw 'x64 only'}
$c=Get-Partition -DriveLetter C
if((Get-Disk -Number $c.DiskNumber).PartitionStyle -ne 'GPT'){throw 'GPT required'}
if((Get-Volume -DriveLetter C).FileSystem -ne 'NTFS'){throw 'NTFS required'}
$bl=Get-BitLockerVolume -MountPoint C:
if($bl.VolumeStatus -ne 'FullyDecrypted'){throw 'BitLocker unsupported in this PoC; do not disable it automatically'}
$before=& reagentc /info
$before|Tee-Object C:\ProgramData\OneKeyBackup\okb-reagent-before.txt
if(($before -join "`n") -notmatch 'Enabled'){throw 'Original WinRE must be Enabled'}
Get-Partition|Select DiskNumber,PartitionNumber,Guid,GptType,DriveLetter,Offset,Size|ConvertTo-Json|Set-Content C:\ProgramData\OneKeyBackup\okb-partitions-base.json -Encoding UTF8
$d=Get-Partition -DriveLetter D -ErrorAction SilentlyContinue
if(-not $d){throw '沒有 D 槽。請先用 PartitionTW 建立 D 槽：https://keelungit.com/partition-tw/'}
if((Get-Volume -DriveLetter D).FileSystem -ne 'NTFS'){throw 'D 槽必須是 NTFS'}
if(Test-Path 'D:\OneKeyBackup\config.ini'){throw 'OneKeyBackup 已安裝；請重新開啟選單'}
$cv=Get-Volume -DriveLetter C
$dv=Get-Volume -DriveLetter D
$need=[math]::Ceiling(($cv.Size-$cv.SizeRemaining)*1.1)
if($dv.Size -lt $need -or $dv.SizeRemaining -lt $need){throw "D 槽空間不足，至少需要 $need 位元組的總容量和可用空間。請先整理 D 槽，或用 PartitionTW 建立較大的 D 槽：https://keelungit.com/partition-tw/"}
$root='D:\OneKeyBackup'
foreach($p in $root,"$root\boot","$root\logs","$root\results","$root\scratch","$root\manifests"){New-Item $p -ItemType Directory -Force|Out-Null}
'OneKeyBackup TW store v1'|Set-Content "$root\store.marker" -Encoding ASCII
# 原版 WinRE 只掛載路徑供讀取，從未 reagentc /disable 或 /setreimage。
$re=(Get-Partition -DiskNumber $c.DiskNumber|Where-Object GptType -match '^\{?de94bba4-06d1-4d40-a16a-bfd50179d6ac\}?$')
if(@($re).Count -ne 1){throw 'Expected exactly one recovery partition'}
$mount='C:\ProgramData\OneKeyBackup\okb-recovery-mount\'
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
Copy-Item C:\ProgramData\OneKeyBackup\okb-offline.exe "$root\boot\okb-offline.exe"
$m='C:\ProgramData\OneKeyBackup\okb-wim-mount'
New-Item $m -ItemType Directory -Force|Out-Null
Native dism @('/Mount-Image',"/ImageFile:$root\boot\okb.wim",'/Index:1',"/MountDir:$m",'/English')
$mounted=$true
try {
 New-Item "$m\OKB" -ItemType Directory -Force|Out-Null
 Copy-Item "$root\boot\okb-offline.exe" "$m\OKB\okb-offline.exe"
 Copy-Item C:\ProgramData\OneKeyBackup\start-okb.cmd "$m\OKB\start-okb.cmd"
 # 介面字型為選用檔：缺少或複製失敗時改用系統字型，不影響安裝。
 foreach($font in (Join-Path $PSScriptRoot 'ui-font.ttf'),(Join-Path $PSScriptRoot '..\gui\ui-font.ttf')){if(Test-Path $font){try{Copy-Item $font "$m\OKB\ui-font.ttf"}catch{Write-Host '介面字型未加入，將使用系統字型。'};break}}
 Copy-Item C:\ProgramData\OneKeyBackup\winpeshl.ini "$m\Windows\System32\winpeshl.ini" -Force
 Native dism @("/Image:$m",'/Get-Packages','/English')
 Native dism @('/Unmount-Image',"/MountDir:$m",'/Commit','/CheckIntegrity','/English')
 $mounted=$false
} finally {if($mounted){& dism /Unmount-Image "/MountDir:$m" /Discard /English}}
Remove-Item $m
# Firmware only needs files on the Windows disk; D retains the repair copies.
$bootRoot = 'C:\OneKeyBackup\boot'
$bootBytes = [double](Get-Item "$root\boot\okb.wim" -Force).Length + [double](Get-Item "$root\boot\boot.sdi" -Force).Length
$freeC = [double](Get-WmiObject Win32_LogicalDisk -Filter "DeviceID='C:'").FreeSpace
if ($freeC -lt ($bootBytes + 256MB)) { throw 'C 槽空間不足，無法安裝離線開機檔，請先釋放空間' }
New-Item $bootRoot -ItemType Directory -Force | Out-Null
$bootHashes = @{}
foreach ($file in 'okb.wim','boot.sdi') {
 $from = "$root\boot\$file"; $to = "$bootRoot\$file"
 Copy-Item $from $to -Force
 $sha = (Get-FileHash $from -Algorithm SHA256).Hash
 if ($sha -ne (Get-FileHash $to -Algorithm SHA256).Hash) { throw '離線開機檔複製後驗證失敗，尚未變更 BCD' }
 $bootHashes[$file] = $sha
}
$bp = @(Get-Partition | Where-Object IsSystem)
if ($bp.Count -ne 1) { throw 'Original boot partition ambiguous' }
$bcdId = [string]$bp[0].Guid
$bcdRelative = 'EFI\Microsoft\Boot\BCD'
function DefaultBootId {
 $lines=& bcdedit /enum '{bootmgr}' /v
 if($LASTEXITCODE -ne 0){throw '無法讀取原本的 Windows 開機設定，已停止安裝'}
 $match=[regex]::Match(($lines -join "`n"),'(?im)^\s*default\s+(\{[0-9a-fA-F-]{36}\})\s*$')
 if(-not $match.Success){throw '找不到原本的 Windows 預設開機項，已停止安裝'}
 return $match.Groups[1].Value
}
$windowsDefault=DefaultBootId
Native bcdedit @('/export',"$root\boot\bcd-before")
function NewBcd([string[]]$BcdArgs){$s=& bcdedit @BcdArgs;if($LASTEXITCODE){throw ($s -join "`n")};$g=[regex]::Match(($s -join ' '),'\{[0-9a-fA-F-]{36}\}').Value;if(-not $g){throw 'BCD new id not found'};$g}
try {
$ram=NewBcd @('/create','/d','OneKeyBackup TW 一鍵還原','/device')
Native bcdedit @('/set',$ram,'ramdisksdidevice','partition=C:')
Native bcdedit @('/set',$ram,'ramdisksdipath','\OneKeyBackup\boot\boot.sdi')
$boot=NewBcd @('/create','/d','OneKeyBackup TW 一鍵還原','/application','osloader')
foreach($name in 'device','osdevice'){Native bcdedit @('/set',$boot,$name,"ramdisk=[C:]\OneKeyBackup\boot\okb.wim,$ram")}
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
@("BcdPartition=$bcdId","BcdRelativePath=$bcdRelative","BootWimSha256=$($bootHashes['okb.wim'])","BootSdiSha256=$($bootHashes['boot.sdi'])") | Add-Content "$root\config.ini" -Encoding ASCII
if((DefaultBootId) -ne $windowsDefault){throw '預設開機項不再是原本的 Windows'}
} catch {
 $reason=$_.Exception.Message
 & bcdedit /import "$root\boot\bcd-before" /clean | Out-Null
 $restored=($LASTEXITCODE -eq 0)
 Remove-Item "$root\config.ini","$root\boot\f3-install-state.json" -Force -ErrorAction SilentlyContinue
 if(-not $restored){throw "安裝已停止，且無法自動還原開機設定。請用 $root\boot\bcd-before 手動修復。原因：$reason"}
 throw "安裝已停止，開機設定已還原成原本的 Windows。原因：$reason"
}
Native bcdedit @('/enum','all','/v')
Native reagentc @('/info')
Get-Partition|Select DiskNumber,PartitionNumber,Guid,GptType,DriveLetter,Offset,Size|ConvertTo-Json|Set-Content "$root\manifests\partitions-prepared.json" -Encoding UTF8
Get-Volume C,D|Select DriveLetter,FileSystem,Size,SizeRemaining|ConvertTo-Json|Set-Content "$root\manifests\capacity-prepared.json" -Encoding UTF8
(Get-FileHash "$root\boot\okb.wim").Hash
(Get-FileHash "$root\boot\okb-offline.exe").Hash
Copy-Item C:\ProgramData\OneKeyBackup\06-show-results.ps1 "$root\06-show-results.ps1"
$who=[Security.Principal.WindowsIdentity]::GetCurrent().Name
$trigger=New-ScheduledTaskTrigger -AtLogOn
$principal=New-ScheduledTaskPrincipal -UserId $who -LogonType Interactive -RunLevel Highest
$action=New-ScheduledTaskAction -Execute 'powershell.exe' -Argument '-NoLogo -NoProfile -ExecutionPolicy Bypass -File D:\OneKeyBackup\06-show-results.ps1'
Register-ScheduledTask -TaskName OKB-PoC-ShowResult -Trigger $trigger -Principal $principal -Action $action -Force|Out-Null
'PREPARED' 
Stop-Transcript
