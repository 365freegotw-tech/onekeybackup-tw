# OneKeyBackup TW x86 Win10 BIOS/MBR PoC. Run only in a reset disposable VM.
param([switch]$DisposableVm)
$ErrorActionPreference='Stop'
if(-not $DisposableVm){throw 'Requires -DisposableVm'}
if(-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)){throw 'Administrator required'}
if([Environment]::Is64BitOperatingSystem){throw 'x86 Windows required'}
$c=Get-Partition -DriveLetter C
$d=Get-Partition -DriveLetter D
if($c.DiskNumber -ne $d.DiskNumber -or (Get-Disk -Number $c.DiskNumber).PartitionStyle -ne 'MBR'){throw 'C and D must be on the same MBR disk'}
if((Get-Volume C).FileSystem -ne 'NTFS' -or (Get-Volume D).FileSystem -ne 'NTFS'){throw 'NTFS required'}
if(Test-Path D:\OneKeyBackup){throw 'Existing store; reset base first'}
Set-TimeZone -Id 'Taipei Standard Time'
New-Item C:\test -ItemType Directory -Force|Out-Null
Start-Transcript C:\test\okb-prepare.log -Force
New-Item HKLM:\SOFTWARE\Policies\Microsoft\Windows\WindowsUpdate\AU -Force|Out-Null
New-ItemProperty HKLM:\SOFTWARE\Policies\Microsoft\Windows\WindowsUpdate\AU -Name NoAutoUpdate -Value 1 -PropertyType DWord -Force|Out-Null
foreach($service in 'wuauserv','UsoSvc','BITS'){Stop-Service $service -Force -ErrorAction SilentlyContinue;Set-Service $service -StartupType Disabled -ErrorAction SilentlyContinue}
$before=& reagentc /info
if($LASTEXITCODE){throw 'reagentc /info failed'}
$before|Set-Content C:\test\okb-reagent-before.txt -Encoding UTF8
$root='D:\OneKeyBackup'
foreach($path in $root,"$root\boot","$root\logs","$root\results","$root\scratch","$root\manifests"){New-Item $path -ItemType Directory -Force|Out-Null}
'OneKeyBackup TW PoC store v1'|Set-Content "$root\store.marker" -Encoding ASCII
$source='C:\Windows\System32\Recovery\winre.wim'
$mounted=$false
$mount='C:\test\okb-recovery-mount\'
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
Copy-Item C:\test\okb-offline.exe "$root\boot\okb-offline.exe"
$imageMount='C:\test\okb-wim-mount'
New-Item $imageMount -ItemType Directory -Force|Out-Null
function Native([string]$program,[string[]]$arg){& $program @arg;if($LASTEXITCODE){throw "$program exited $LASTEXITCODE"}}
Native dism @('/Mount-Image',"/ImageFile:$root\boot\okb.wim",'/Index:1',"/MountDir:$imageMount",'/English')
$wimMounted=$true
try {
 New-Item "$imageMount\OKB" -ItemType Directory -Force|Out-Null
 Copy-Item C:\test\okb-offline.exe "$imageMount\OKB\okb-offline.exe"
 Copy-Item C:\test\start-okb.cmd "$imageMount\OKB\start-okb.cmd"
 # 介面字型為選用檔：缺少或複製失敗時改用系統字型，不影響安裝。
 foreach($font in 'C:\test\ui-font.ttf',(Join-Path $PSScriptRoot 'ui-font.ttf'),(Join-Path $PSScriptRoot '..\gui\ui-font.ttf')){if(Test-Path $font){try{Copy-Item $font "$imageMount\OKB\ui-font.ttf"}catch{Write-Host '介面字型未加入，將使用系統字型。'};break}}
 Copy-Item C:\test\winpeshl.ini "$imageMount\Windows\System32\winpeshl.ini" -Force
 Native dism @('/Unmount-Image',"/MountDir:$imageMount",'/Commit','/CheckIntegrity','/English')
 $wimMounted=$false
} finally {if($wimMounted){& dism /Unmount-Image "/MountDir:$imageMount" /Discard /English}}
Remove-Item $imageMount
Native bcdedit @('/export',"$root\boot\bcd-before")
function NewBcd([string[]]$arg){$output=& bcdedit @arg;if($LASTEXITCODE){throw ($output -join ' ')};$guid=[regex]::Match(($output -join ' '),'\{[0-9a-fA-F-]{36}\}').Value;if(-not $guid){throw "BCD id absent: $output"};$guid}
$ram=NewBcd @('/create','/d','OneKeyBackup TW ramdisk','/device')
Native bcdedit @('/set',$ram,'ramdisksdidevice','partition=D:')
Native bcdedit @('/set',$ram,'ramdisksdipath','\OneKeyBackup\boot\boot.sdi')
$boot=NewBcd @('/create','/d','OneKeyBackup TW','/application','osloader')
foreach($field in 'device','osdevice'){Native bcdedit @('/set',$boot,$field,"ramdisk=[D:]\OneKeyBackup\boot\okb.wim,$ram")}
Native bcdedit @('/set',$boot,'path','\windows\system32\boot\winload.exe')
Native bcdedit @('/set',$boot,'systemroot','\windows')
Native bcdedit @('/set',$boot,'inherit','{bootloadersettings}')
Native bcdedit @('/set',$boot,'winpe','yes')
Native bcdedit @('/set',$boot,'detecthal','yes')
Native bcdedit @('/set',$boot,'recoveryenabled','no')
Native bcdedit @('/displayorder',$boot,'/addlast')
Native bcdedit @('/timeout','5')
Native bcdedit @('/set','{bootmgr}','displaybootmenu','yes')
$systemId=(& C:\test\okb-windows.exe --identity C).Trim()
$dataId=(& C:\test\okb-windows.exe --identity D).Trim()
if($LASTEXITCODE -or -not $systemId -or -not $dataId){throw 'MBR partition identity failed'}
@('[OKB]',"SystemPartition=$systemId","DataPartition=$dataId","BootId=$boot","RamdiskId=$ram")|Set-Content "$root\config.ini" -Encoding ASCII
Native reagentc @('/info')
Native bcdedit @('/enum','all','/v')
Copy-Item C:\test\06-show-results.ps1 "$root\06-show-results.ps1"
'PREPARED'
Stop-Transcript
