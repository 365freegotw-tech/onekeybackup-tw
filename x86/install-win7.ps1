# OneKeyBackup TW Win7 x86 installer — keelungIT — MIT
$ErrorActionPreference = "Stop"
# Resolve this script in its own scope, including PowerShell 2 on Windows 7.
$okbScriptDir=Split-Path -Parent $MyInvocation.MyCommand.Path
if ($env:PROCESSOR_ARCHITECTURE -ne "x86") { throw "x86 required" }
$root = "D:\OneKeyBackup"
if (Test-Path "$root\config.ini") { throw "OneKeyBackup already installed" }

$c=Get-WmiObject Win32_LogicalDisk -Filter "DeviceID='C:'"
$d=Get-WmiObject Win32_LogicalDisk -Filter "DeviceID='D:'"
if(-not $d){throw '只有 C 槽。請先用 PartitionTW 建立 D 槽：https://keelungit.com/partition-tw/'}
if($c.FileSystem -ne 'NTFS' -or $d.FileSystem -ne 'NTFS'){throw 'C 與 D 都必須是 NTFS'}
$need=[math]::Ceiling(([double]$c.Size-[double]$c.FreeSpace)*1.1)
if([double]$d.Size -lt $need -or [double]$d.FreeSpace -lt $need){throw 'D 槽空間不足，請先整理 D 槽或用 PartitionTW 建立較大的 D 槽：https://keelungit.com/partition-tw/'}
$local='C:\ProgramData\OneKeyBackup'
New-Item $local -ItemType Directory -Force | Out-Null
Copy-Item (Join-Path $okbScriptDir '*') $local -Force
foreach ($d in $root, "$root\boot", "$root\logs", "$root\results", "$root\scratch", "$root\manifests") {
  New-Item $d -ItemType Directory -Force | Out-Null
}
"OneKeyBackup TW store v1" | Set-Content "$root\store.marker" -Encoding ASCII

function Native($program, $arguments) {
  & $program @arguments
  if ($LASTEXITCODE) { throw "$program exited $LASTEXITCODE" }
}
function Hash($p) {
  $f = [IO.File]::OpenRead($p)
  try {
    $s = [Security.Cryptography.SHA256]::Create()
    ([BitConverter]::ToString($s.ComputeHash($f))).Replace("-", "").ToLower()
  } finally { $f.Close() }
}

# Record product binary hashes
@(
  "okb-offline.exe=" + (Hash "C:\ProgramData\OneKeyBackup\okb-offline.exe"),
  "okb-windows.exe=" + (Hash "C:\ProgramData\OneKeyBackup\okb-windows.exe"),
  "wimlib-imagex.exe=" + (Hash "C:\ProgramData\OneKeyBackup\wimlib-imagex.exe"),
  "libwim-15.dll=" + (Hash "C:\ProgramData\OneKeyBackup\libwim-15.dll"),
  "okb-winre-launcher.exe=" + (Hash "C:\ProgramData\OneKeyBackup\okb-winre-launcher.exe")
) | Set-Content "$root\manifests\binary-hashes.txt" -Encoding ASCII

$source = "C:\Windows\System32\Recovery\winre.wim"
if (-not (Test-Path $source) -and (Test-Path C:\Recovery)) {
  $candidates = @(Get-ChildItem C:\Recovery -Recurse -Force | Where-Object { -not $_.PSIsContainer -and $_.Name -ieq "winre.wim" })
  if ($candidates.Count -gt 1) { throw "Ambiguous WinRE files under C Recovery" }
  if ($candidates.Count -eq 1) { $source = $candidates[0].FullName }
}
if (-not (Test-Path $source)) {
  $re = & reagentc /info
  $m = [regex]::Match(($re -join " "), "harddisk(\d+)\\partition(\d+)")
  if (-not $m.Success) { throw "Cannot locate original WinRE" }
  "select disk $($m.Groups[1].Value)`r`nselect partition $($m.Groups[2].Value)`r`nassign letter=R`r`nexit" | Set-Content C:\ProgramData\OneKeyBackup\mount-re.txt -Encoding ASCII
  Native diskpart @("/s", "C:\ProgramData\OneKeyBackup\mount-re.txt")
  $source = "R:\Recovery\WindowsRE\winre.wim"
  if (-not (Test-Path $source)) {
    $found = Get-ChildItem R:\Recovery -Recurse -Force | Where-Object { $_.Name -ieq "winre.wim" } | Select-Object -First 1
    if (-not $found) { throw "Original WinRE absent" }
    $source = $found.FullName
  }
}

(Hash $source).ToUpper() | Set-Content "$root\manifests\original-winre-sha256.txt" -Encoding ASCII
$source | Set-Content "$root\manifests\original-winre-path.txt" -Encoding ASCII
Copy-Item $source "$root\boot\okb.wim"
(Get-Item "$root\boot\okb.wim" -Force).IsReadOnly = $false
$sdi = Join-Path (Split-Path $source) "boot.sdi"
if (-not (Test-Path $sdi)) { $sdi = "C:\Windows\Boot\DVD\PCAT\boot.sdi" }
Copy-Item $sdi "$root\boot\boot.sdi"

$mount = "C:\ProgramData\OneKeyBackup\okb-wim-mount"
New-Item $mount -ItemType Directory -Force | Out-Null
Native dism @("/Mount-Wim", "/WimFile:$root\boot\okb.wim", "/Index:1", "/MountDir:$mount", "/English")
$mounted = $true
try {
  "ping.exe=" + (Test-Path "$mount\Windows\System32\ping.exe")
  New-Item "$mount\OKB" -ItemType Directory -Force | Out-Null
  foreach ($f in "okb-offline.exe", "wimlib-imagex.exe", "libwim-15.dll", "okb-winre-launcher.exe") {
    Copy-Item "C:\ProgramData\OneKeyBackup\$f" "$mount\OKB\$f"
  }
  # 介面字型為選用檔：缺少或複製失敗時改用系統字型，不影響安裝。
  foreach($font in (Join-Path $okbScriptDir 'ui-font.ttf'),(Join-Path $okbScriptDir '..\gui\ui-font.ttf')){if(Test-Path $font){try{Copy-Item $font "$mount\OKB\ui-font.ttf"}catch{Write-Host '介面字型未加入，將使用系統字型。'};break}}
  $wini = "$mount\Windows\System32\winpeshl.ini"
  if (Test-Path $wini) { & takeown /f $wini | Out-Null; & icacls $wini /grant "*S-1-5-18:F" /grant "*S-1-5-32-544:F" | Out-Null; & attrib -r -s -h $wini }
  @('[LaunchApp]','AppPath=X:\OKB\okb-winre-launcher.exe') | Set-Content $wini -Encoding ASCII -Force
  @('@echo off','wpeinit','X:\OKB\okb-offline.exe','exit /b %errorlevel%') | Set-Content "$mount\OKB\start-okb.cmd" -Encoding ASCII
  Native dism @("/Unmount-Wim", "/MountDir:$mount", "/Commit", "/English")
  $mounted = $false
} finally {
  if ($mounted) { & dism /Unmount-Wim "/MountDir:$mount" /Discard /English }
}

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
 $sha = (Hash $from)
 if ($sha -ne (Hash $to)) { throw '離線開機檔複製後驗證失敗，尚未變更 BCD' }
 $bootHashes[$file] = $sha
}
$cp = @(Get-WmiObject -Query 'ASSOCIATORS OF {Win32_LogicalDisk.DeviceID="C:"} WHERE AssocClass=Win32_LogicalDiskToPartition')
if ($cp.Count -ne 1) { throw 'C partition identity ambiguous' }
$bp = @(Get-WmiObject Win32_DiskPartition | Where-Object { $_.DiskIndex -eq $cp[0].DiskIndex -and $_.BootPartition })
if ($bp.Count -ne 1) { throw 'Original boot partition ambiguous' }
$bd = Get-WmiObject Win32_DiskDrive -Filter "Index=$($bp[0].DiskIndex)"
$bcdId = '{0:X8}:{1:X16}' -f [uint32]$bd.Signature,[uint64]$bp[0].StartingOffset
$bcdRelative = 'Boot\BCD'
function DefaultBootId {
  $lines = & bcdedit /enum '{bootmgr}' /v
  if ($LASTEXITCODE -ne 0) { throw '無法讀取原本的 Windows 開機設定，已停止安裝' }
  $match = [regex]::Match(($lines -join "`n"), '(?im)^\s*default\s+(\{[0-9a-fA-F-]{36}\})\s*$')
  if (-not $match.Success) { throw '找不到原本的 Windows 預設開機項，已停止安裝' }
  return $match.Groups[1].Value
}
$windowsDefault = DefaultBootId
Native bcdedit @("/export", "$root\boot\bcd-before")
function NewBcd($arguments) {
  $o = & bcdedit @arguments
  if ($LASTEXITCODE) { throw "BCD create failed" }
  $id = [regex]::Match(($o -join " "), "\{[0-9a-fA-F-]{36}\}").Value
  if (-not $id) { throw "BCD id absent" }
  $id
}
try {
$ram = NewBcd @("/create", "/d", "OneKeyBackup TW", "/device")
Native bcdedit @("/set", $ram, "ramdisksdidevice", "partition=C:")
Native bcdedit @("/set", $ram, "ramdisksdipath", "\OneKeyBackup\boot\boot.sdi")
$boot = NewBcd @("/create", "/d", "OneKeyBackup TW", "/application", "osloader")
foreach ($field in "device", "osdevice") {
  Native bcdedit @("/set", $boot, $field, "ramdisk=[C:]\OneKeyBackup\boot\okb.wim,$ram")
}
foreach ($pair in @(@("path", "\windows\system32\boot\winload.exe"), @("systemroot", "\windows"), @("inherit", "{bootloadersettings}"), @("winpe", "yes"), @("detecthal", "yes"), @("recoveryenabled", "no"))) {
  Native bcdedit @("/set", $boot, $pair[0], $pair[1])
}
Native bcdedit @("/displayorder", $boot, "/addlast")
Native bcdedit @("/timeout", "20")
Native bcdedit @("/set", "{bootmgr}", "displaybootmenu", "yes")

$systemId = (& C:\ProgramData\OneKeyBackup\okb-windows.exe --identity C).Trim()
$dataId = (& C:\ProgramData\OneKeyBackup\okb-windows.exe --identity D).Trim()
if (-not $systemId -or -not $dataId) { throw "Partition identity absent" }
@("[OKB]", "SystemPartition=$systemId", "DataPartition=$dataId", "BootId=$boot", "RamdiskId=$ram") | Set-Content "$root\config.ini" -Encoding ASCII
@("BcdPartition=$bcdId","BcdRelativePath=$bcdRelative","BootWimSha256=$($bootHashes['okb.wim'])","BootSdiSha256=$($bootHashes['boot.sdi'])") | Add-Content "$root\config.ini" -Encoding ASCII
if ((DefaultBootId) -ne $windowsDefault) { throw '預設開機項不再是原本的 Windows' }
} catch {
  $reason = $_.Exception.Message
  & bcdedit /import "$root\boot\bcd-before" | Out-Null
  $restored = ($LASTEXITCODE -eq 0)
  Remove-Item "$root\config.ini" -Force -ErrorAction SilentlyContinue
  if (-not $restored) { throw "安裝已停止，且無法自動還原開機設定。請用 $root\boot\bcd-before 手動修復。原因：$reason" }
  throw "安裝已停止，開機設定已還原成原本的 Windows。原因：$reason"
}
Native reagentc @("/info")
"PREPARED_WIN7"
