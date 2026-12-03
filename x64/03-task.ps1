# OneKeyBackup TW PoC — keelungIT — MIT
param([ValidateSet('backup','restore','inventory')][string]$Action,[Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]{1,64}$')][string]$Id,[int]$Index=1,[switch]$Reboot,[switch]$TestFillAfterPreflight)
$ErrorActionPreference='Stop'
$root='D:\OneKeyBackup'
if(Test-Path "$root\task.ini"){throw 'Pending task exists'}
if(Test-Path "$root\task.running.ini"){throw 'Running task exists; inspect failure first'}
if(Test-Path "$root\results\$Id.json"){throw 'Task id already used'}
$c=Get-Partition -DriveLetter C
$cfg=Get-Content "$root\config.ini"
$boot=($cfg|Where-Object{$_ -like 'BootId=*'}).Substring(7)
$sg=($cfg|Where-Object{$_ -like 'SystemGuid=*'}).Substring(11)
if($sg -ne $c.Guid){throw 'System partition identity changed'}
$v=Get-Volume C
$estimate=$v.Size-$v.SizeRemaining # first image: coefficient 1.0
if(Test-Path "$root\images.wim"){$estimate=[uint64]([math]::Ceiling($estimate*0.70))} # point1 measured 0.455; 0.70 allows margin
$lines=@('[OKB]',"Id=$Id","Action=$Action","EstimateBytes=$estimate")
if($Action -eq 'restore'){
 $lines+=@("Index=$Index","ImageSha256=$((Get-FileHash "$root\images.wim").Hash)","ConfirmSystemGuid=$sg")
}
if($TestFillAfterPreflight){if(-not(Test-Path "$root\poc-disposable.marker")){throw 'VM test marker missing'};$lines+='TestFillAfterPreflight=1'}
$lines|Set-Content "$root\task.ini.tmp" -Encoding ASCII
Move-Item "$root\task.ini.tmp" "$root\task.ini"
Get-Content "$root\task.ini"
& bcdedit /bootsequence $boot
if($LASTEXITCODE){Remove-Item "$root\task.ini";throw 'bootsequence failed'}
if($Reboot){& shutdown /r /t 3}
