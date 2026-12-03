param(
 [ValidateSet('x64','x86')][string]$Arch,
 [ValidateSet('install','backup','restore','list')][string]$Action
)
$ErrorActionPreference='Stop'
# Resolve this script in its own scope, including PowerShell 2 on Windows 7.
$okbScriptDir=Split-Path -Parent $MyInvocation.MyCommand.Path
$root='D:\OneKeyBackup'
$installer=Join-Path $okbScriptDir "$Arch\install.ps1"
$task=Join-Path $okbScriptDir "$Arch\03-task.ps1"
function Need-Data {
 if(-not(Test-Path 'D:\')){throw '只有 C 槽，請先用 PartitionTW 建立 D 槽：https://keelungit.com/partition-tw/'}
 if(-not(Test-Path "$root\config.ini")){throw '離線環境尚未安裝，請重新開啟 OneKeyBackup.cmd'}
}
function Time-Points {
 $image="$root\images.wim"
 if(-not(Test-Path $image)){Write-Host '目前沒有備份時間點。';return @()}
 if($Arch -eq 'x64'){
  $lines=@(& dism "/Get-WimInfo" "/WimFile:$image" /English)
 }else{
  $lines=@(& (Join-Path $okbScriptDir 'x86\wimlib-imagex.exe') info $image)
 }
 if($LASTEXITCODE -ne 0){throw '無法讀取備份時間點；請檢查 WIM 檔案'}
 $points=@();$index=0
 foreach($line in $lines){
  if($line -match '^\s*(Index|Image Index)\s*:\s*(\d+)'){$index=[int]$Matches[2]}
  if($index -gt 0 -and $line -match '^\s*(Name|Image Name)\s*:\s*(.+)$'){
   $points+=New-Object PSObject -Property @{Index=$index;Name=$Matches[2].Trim()};$index=0
  }
 }
 if($points.Count -eq 0){$lines|ForEach-Object{Write-Host $_};throw '無法解析時間點清單，已停止操作'}
 Write-Host '已有的備份時間點：'
 $points|Sort-Object Index|ForEach-Object{Write-Host ("{0}  {1}" -f $_.Index,$_.Name)}
 return $points
}
try {
 if($Action -eq 'install'){
  if(-not(Test-Path "$root\config.ini")){
   Write-Host '第一次使用，正在安裝離線環境與開機項。這可能需要數分鐘。'
   & $installer
   if(-not(Test-Path "$root\config.ini")){throw '安裝沒有完成'}
   Write-Host '安裝完成。'
  }
  exit 0
 }
 Need-Data
 if($Action -eq 'list'){Time-Points|Out-Null;exit 0}
 if($Action -eq 'backup'){
  $c=Get-WmiObject Win32_LogicalDisk -Filter "DeviceID='C:'"
  $d=Get-WmiObject Win32_LogicalDisk -Filter "DeviceID='D:'"
  $estimate=[double]($c.Size-$c.FreeSpace)
  $need=[math]::Ceiling($estimate*1.1)
  if([double]$d.Size -lt $need -or [double]$d.FreeSpace -lt $need){throw ("D 槽空間不足。預估至少需要 {0:N1} GB 的可用空間與總容量；請先整理 D 槽，或用 PartitionTW 建立較大的 D 槽：https://keelungit.com/partition-tw/" -f ($need/1GB))}
  Write-Host '接下來會重新開機，在 Windows 外備份 C 槽並建立新時間點。'
  Write-Host '大約 10～60 分鐘，依 C 槽資料量與磁碟速度而定；期間不要關機。'
  if((Read-Host '確認後請輸入 BACKUP') -cne 'BACKUP'){Write-Host '已取消。';exit 0}
  $id='p'+(Get-Date -Format 'yyyyMMdd-HHmmss')
  if($Arch -eq 'x64'){& $task -Action backup -Id $id}else{& (Join-Path $okbScriptDir 'x86\okb-windows.exe') backup $id}
  if($LASTEXITCODE -ne 0){throw '建立備份任務失敗，沒有重新開機'}
  & shutdown /r /t 3
  if($LASTEXITCODE -ne 0){throw '重新開機指令失敗'}
  exit 0
 }
 if($Action -eq 'restore'){
  $points=@(Time-Points)
  $choice=Read-Host '請輸入要還原的時間點編號'
  if($choice -notmatch '^[1-9][0-9]*$'){throw '時間點編號無效'}
  $selected=@($points|Where-Object{$_.Index -eq [int]$choice})
  if($selected.Count -ne 1){throw '找不到這個時間點'}
  Write-Host ("即將把 C 槽恢復成時間點 {0}（編號 {1}）。現有 C 槽內容會被覆蓋。" -f $selected[0].Name,$choice)
  Write-Host '接下來會重新開機進入離線環境，大約 10～60 分鐘；期間不要關機。'
  if((Read-Host "確定要還原，請輸入 RESTORE $choice") -cne "RESTORE $choice"){Write-Host '已取消。';exit 0}
  $id='r'+(Get-Date -Format 'yyyyMMdd-HHmmss')
  if($Arch -eq 'x64'){& $task -Action restore -Id $id -Index ([int]$choice)}else{& (Join-Path $okbScriptDir 'x86\okb-windows.exe') restore $choice $id}
  if($LASTEXITCODE -ne 0){throw '建立還原任務失敗，沒有重新開機'}
  & shutdown /r /t 3
  if($LASTEXITCODE -ne 0){throw '重新開機指令失敗'}
  exit 0
 }
}catch{
 Write-Host ('操作未完成：'+$_.Exception.Message) -ForegroundColor Red
 exit 1
}
