# OneKeyBackup TW x86 Win10 BIOS/MBR PoC. Run only in a reset disposable VM.
$ErrorActionPreference='Stop'
if(-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)){throw 'Administrator required'}
if([Environment]::Is64BitOperatingSystem){throw 'x86 Windows required'}
$c=Get-Partition -DriveLetter C
$d=Get-Partition -DriveLetter D
if((Get-Disk -Number $c.DiskNumber).PartitionStyle -ne 'MBR' -or (Get-Disk -Number $d.DiskNumber).PartitionStyle -ne 'MBR'){throw 'C and D must use MBR; separate disks are supported'}
if((Get-Volume C).FileSystem -ne 'NTFS' -or (Get-Volume D).FileSystem -ne 'NTFS'){throw 'NTFS required'}
if(Test-Path 'D:\OneKeyBackup\config.ini'){throw 'OneKeyBackup 已安裝'}
$cv=Get-Volume -DriveLetter C
$dv=Get-Volume -DriveLetter D
$need=[math]::Ceiling(($cv.Size-$cv.SizeRemaining)*1.1)
if($dv.Size -lt $need -or $dv.SizeRemaining -lt $need){throw 'D 槽空間不足，請整理 D 槽或用 PartitionTW 建立較大的 D 槽：https://keelungit.com/partition-tw/'}
$local='C:\ProgramData\OneKeyBackup'
New-Item $local -ItemType Directory -Force|Out-Null
Copy-Item (Join-Path $PSScriptRoot '*') $local -Force
Start-Transcript "$local\okb-prepare.log" -Force
$before=& reagentc /info
if($LASTEXITCODE){throw 'reagentc /info failed'}
$before|Set-Content C:\ProgramData\OneKeyBackup\okb-reagent-before.txt -Encoding UTF8
$root='D:\OneKeyBackup'
foreach($path in $root,"$root\boot","$root\logs","$root\results","$root\scratch","$root\manifests"){New-Item $path -ItemType Directory -Force|Out-Null}
'OneKeyBackup TW store v1'|Set-Content "$root\store.marker" -Encoding ASCII
$source='C:\Windows\System32\Recovery\winre.wim'
$mounted=$false
$mount='C:\ProgramData\OneKeyBackup\okb-recovery-mount\'
if(-not(Test-Path $source)){
 $location=($before -join ' ')
 $match=[regex]::Match($location,'harddisk(\d+)\\partition(\d+)')
 if(-not $match.Success){throw "Cannot locate existing WinRE: $location"}
 New-Item $mount -ItemType Directory -Force|Out-Null
 Add-PartitionAccessPath -DiskNumber ([int]$match.Groups[1].Value) -PartitionNumber ([int]$match.Groups[2].Value) -AccessPath $mount
 $mounted=$true
 $source=Join-Path $mount 'Recovery\WindowsRE\winre.wim'
}
try {
 if(-not(Test-Path $source)){throw "Original WinRE WIM absent: $source"}
 (Get-FileHash $source -Algorithm SHA256).Hash|Set-Content "$root\manifests\original-winre-sha256.txt" -Encoding ASCII
 Copy-Item $source "$root\boot\okb.wim"
 $sdi=Join-Path (Split-Path $source) 'boot.sdi'
 if(-not(Test-Path $sdi)){$sdi='C:\Windows\Boot\DVD\PCAT\boot.sdi'}
 if(-not(Test-Path $sdi)){throw 'boot.sdi absent'}
 Copy-Item $sdi "$root\boot\boot.sdi"
} finally {
 if($mounted){Remove-PartitionAccessPath -DiskNumber ([int]$match.Groups[1].Value) -PartitionNumber ([int]$match.Groups[2].Value) -AccessPath $mount;Remove-Item $mount}
}
Copy-Item C:\ProgramData\OneKeyBackup\okb-offline.exe "$root\boot\okb-offline.exe"
$imageMount='C:\ProgramData\OneKeyBackup\okb-wim-mount'
New-Item $imageMount -ItemType Directory -Force|Out-Null
function Native([string]$program,[string[]]$arg){& $program @arg;if($LASTEXITCODE){throw "$program exited $LASTEXITCODE"}}
Native dism @('/Mount-Image',"/ImageFile:$root\boot\okb.wim",'/Index:1',"/MountDir:$imageMount",'/English')
$wimMounted=$true
try {
 New-Item "$imageMount\OKB" -ItemType Directory -Force|Out-Null
 Copy-Item C:\ProgramData\OneKeyBackup\okb-offline.exe "$imageMount\OKB\okb-offline.exe"
 Copy-Item C:\ProgramData\OneKeyBackup\start-okb.cmd "$imageMount\OKB\start-okb.cmd"
 # 介面字型為選用檔：缺少或複製失敗時改用系統字型，不影響安裝。
 foreach($font in (Join-Path $PSScriptRoot 'ui-font.ttf'),(Join-Path $PSScriptRoot '..\gui\ui-font.ttf')){if(Test-Path $font){try{Copy-Item $font "$imageMount\OKB\ui-font.ttf"}catch{Write-Host '介面字型未加入，將使用系統字型。'};break}}
 Copy-Item C:\ProgramData\OneKeyBackup\winpeshl.ini "$imageMount\Windows\System32\winpeshl.ini" -Force
 Native dism @('/Unmount-Image',"/MountDir:$imageMount",'/Commit','/CheckIntegrity','/English')
 $wimMounted=$false
} finally {if($wimMounted){& dism /Unmount-Image "/MountDir:$imageMount" /Discard /English}}
Remove-Item $imageMount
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
$bd = Get-Disk -Number $bp[0].DiskNumber
$bcdId = '{0:X8}:{1:X16}' -f [uint32]$bd.Signature,[uint64]$bp[0].Offset
$bcdRelative = 'Boot\BCD'
function DefaultBootId {
 $lines=& bcdedit /enum '{bootmgr}' /v
 if($LASTEXITCODE -ne 0){throw '無法讀取原本的 Windows 開機設定，已停止安裝'}
 $match=[regex]::Match(($lines -join "`n"),'(?im)^\s*default\s+(\{[0-9a-fA-F-]{36}\})\s*$')
 if(-not $match.Success){throw '找不到原本的 Windows 預設開機項，已停止安裝'}
 return $match.Groups[1].Value
}
$windowsDefault=DefaultBootId
Native bcdedit @('/export',"$root\boot\bcd-before")
function NewBcd([string[]]$arg){$output=& bcdedit @arg;if($LASTEXITCODE){throw ($output -join ' ')};$guid=[regex]::Match(($output -join ' '),'\{[0-9a-fA-F-]{36}\}').Value;if(-not $guid){throw "BCD id absent: $output"};$guid}
try {
$ram=NewBcd @('/create','/d','OneKeyBackup TW ramdisk','/device')
Native bcdedit @('/set',$ram,'ramdisksdidevice','partition=C:')
Native bcdedit @('/set',$ram,'ramdisksdipath','\OneKeyBackup\boot\boot.sdi')
$boot=NewBcd @('/create','/d','OneKeyBackup TW','/application','osloader')
foreach($field in 'device','osdevice'){Native bcdedit @('/set',$boot,$field,"ramdisk=[C:]\OneKeyBackup\boot\okb.wim,$ram")}
Native bcdedit @('/set',$boot,'path','\windows\system32\boot\winload.exe')
Native bcdedit @('/set',$boot,'systemroot','\windows')
Native bcdedit @('/set',$boot,'inherit','{bootloadersettings}')
Native bcdedit @('/set',$boot,'winpe','yes')
Native bcdedit @('/set',$boot,'detecthal','yes')
Native bcdedit @('/set',$boot,'recoveryenabled','no')
Native bcdedit @('/displayorder',$boot,'/addlast')
Native bcdedit @('/timeout','5')
Native bcdedit @('/set','{bootmgr}','displaybootmenu','yes')
$systemId=(& C:\ProgramData\OneKeyBackup\okb-windows.exe --identity C).Trim()
$dataId=(& C:\ProgramData\OneKeyBackup\okb-windows.exe --identity D).Trim()
if($LASTEXITCODE -or -not $systemId -or -not $dataId){throw 'MBR partition identity failed'}
@('[OKB]',"SystemPartition=$systemId","DataPartition=$dataId","BootId=$boot","RamdiskId=$ram")|Set-Content "$root\config.ini" -Encoding ASCII
@("BcdPartition=$bcdId","BcdRelativePath=$bcdRelative","BootWimSha256=$($bootHashes['okb.wim'])","BootSdiSha256=$($bootHashes['boot.sdi'])") | Add-Content "$root\config.ini" -Encoding ASCII
if((DefaultBootId) -ne $windowsDefault){throw '預設開機項不再是原本的 Windows'}
} catch {
 $reason=$_.Exception.Message
 & bcdedit /import "$root\boot\bcd-before" | Out-Null
 $restored=($LASTEXITCODE -eq 0)
 Remove-Item "$root\config.ini" -Force -ErrorAction SilentlyContinue
 if(-not $restored){throw "安裝已停止，且無法自動還原開機設定。請用 $root\boot\bcd-before 手動修復。原因：$reason"}
 throw "安裝已停止，開機設定已還原成原本的 Windows。原因：$reason"
}
Native reagentc @('/info')
Native bcdedit @('/enum','all','/v')
Copy-Item C:\ProgramData\OneKeyBackup\06-show-results.ps1 "$root\06-show-results.ps1"
'PREPARED'
Stop-Transcript
