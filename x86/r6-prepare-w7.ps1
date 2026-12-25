# PS2-compatible setup for Win7 x86 r6 run from clean base snapshot.
$ErrorActionPreference = "Stop"
if ($env:PROCESSOR_ARCHITECTURE -ne "x86") { throw "x86 required" }
$root = "D:\OneKeyBackup"
if (Test-Path $root) { throw "Existing store; reset base first" }

# Copy latest r5 helper scripts and Win7 WinRE launcher from control-v2.iso (E:)
Copy-Item E:\r5-fixtures-w7.ps1, E:\r5-verify-w7.ps1 C:\test -Force
Copy-Item E:\okb-winre-launcher.exe C:\test -Force

foreach ($s in "wuauserv", "BITS") {
  Stop-Service $s -Force -ErrorAction SilentlyContinue
  Set-Service $s -StartupType Disabled
}
& tzutil /s "Taipei Standard Time"

foreach ($d in $root, "$root\boot", "$root\logs", "$root\results", "$root\scratch", "$root\manifests") {
  New-Item $d -ItemType Directory -Force | Out-Null
}
if (Test-Path D:\r5-win7-install-check.txt) {
  Copy-Item D:\r5-win7-install-check.txt "$root\logs\install-check.txt"
}
"OneKeyBackup TW PoC store v1" | Set-Content "$root\store.marker" -Encoding ASCII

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
  "okb-offline.exe=" + (Hash "C:\test\okb-offline.exe"),
  "okb-windows.exe=" + (Hash "C:\test\okb-windows.exe"),
  "wimlib-imagex.exe=" + (Hash "C:\test\wimlib-imagex.exe"),
  "libwim-15.dll=" + (Hash "C:\test\libwim-15.dll")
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
  "select disk $($m.Groups[1].Value)`r`nselect partition $($m.Groups[2].Value)`r`nassign letter=R`r`nexit" | Set-Content C:\test\mount-re.txt -Encoding ASCII
  Native diskpart @("/s", "C:\test\mount-re.txt")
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

$mount = "C:\test\okb-wim-mount"
New-Item $mount -ItemType Directory -Force | Out-Null
Native dism @("/Mount-Wim", "/WimFile:$root\boot\okb.wim", "/Index:1", "/MountDir:$mount", "/English")
$mounted = $true
try {
  "ping.exe=" + (Test-Path "$mount\Windows\System32\ping.exe")
  New-Item "$mount\OKB" -ItemType Directory -Force | Out-Null
  foreach ($f in "okb-offline.exe", "wimlib-imagex.exe", "libwim-15.dll", "okb-winre-launcher.exe") {
    Copy-Item "C:\test\$f" "$mount\OKB\$f"
  }
  # 介面字型為選用檔：缺少或複製失敗時改用系統字型，不影響安裝。
  foreach($font in 'C:\test\ui-font.ttf','C:\test\gui\ui-font.ttf'){if(Test-Path $font){try{Copy-Item $font "$mount\OKB\ui-font.ttf"}catch{Write-Host '介面字型未加入，將使用系統字型。'};break}}
  $wini = "$mount\Windows\System32\winpeshl.ini"
  if (Test-Path $wini) { & takeown /f $wini | Out-Null; & icacls $wini /grant "*S-1-5-18:F" /grant "*S-1-5-32-544:F" | Out-Null; & attrib -r -s -h $wini }
  @("[LaunchApp]", "AppPath=X:\OKB\okb-winre-launcher.exe") | Set-Content $wini -Encoding ASCII -Force
  @(
    "@echo off",
    "wpeinit",
    "for %%d in (C D E F G H I J K L M N O P Q R S T U V W Y Z) do if exist %%d:\OneKeyBackup\store.marker set STORE=%%d:\OneKeyBackup",
    "if exist %STORE%\logs\win7-winre-dism-help.txt goto run_okb",
    "mode con cols=92 lines=34",
    "dism /? > %STORE%\logs\win7-winre-dism-help.txt 2>&1",
    "echo %errorlevel% > %STORE%\logs\win7-winre-dism-help-exit.txt",
    "dism /Capture-Image /? > %STORE%\logs\win7-winre-capture-help.txt 2>&1",
    "echo %errorlevel% > %STORE%\logs\win7-winre-capture-exit.txt",
    "dism /English /Capture-Image /? > %STORE%\logs\win7-winre-capture-help-en.txt 2>&1",
    "echo %errorlevel% > %STORE%\logs\win7-winre-capture-exit-en.txt",
    "echo === STEP 1A: Win7 WinRE dism /? ===",
    "for /f ""eol=# delims="" %%L in (%STORE%\logs\win7-winre-dism-help.txt) do echo %%L",
    "ping -n 11 127.0.0.1 >nul",
    "cls",
    "echo === STEP 1B: Win7 WinRE dism /Capture-Image /? ===",
    "type %STORE%\logs\win7-winre-capture-help.txt",
    "echo.",
    "echo === Win7 WinRE dism /English /Capture-Image /? ===",
    "type %STORE%\logs\win7-winre-capture-help-en.txt",
    "echo.",
    "echo CAPTURE_EXIT_ZH:",
    "type %STORE%\logs\win7-winre-capture-exit.txt",
    "echo CAPTURE_EXIT_EN:",
    "type %STORE%\logs\win7-winre-capture-exit-en.txt",
    "ping -n 11 127.0.0.1 >nul",
    "cls",
    ":run_okb",
    "X:\OKB\okb-offline.exe",
    "exit /b %errorlevel%"
  ) | Set-Content "$mount\OKB\start-okb.cmd" -Encoding ASCII
  Native dism @("/Unmount-Wim", "/MountDir:$mount", "/Commit", "/English")
  $mounted = $false
} finally {
  if ($mounted) { & dism /Unmount-Wim "/MountDir:$mount" /Discard /English }
}

Native bcdedit @("/export", "$root\boot\bcd-before")
function NewBcd($arguments) {
  $o = & bcdedit @arguments
  if ($LASTEXITCODE) { throw "BCD create failed" }
  $id = [regex]::Match(($o -join " "), "\{[0-9a-fA-F-]{36}\}").Value
  if (-not $id) { throw "BCD id absent" }
  $id
}
$ram = NewBcd @("/create", "/d", "OneKeyBackup TW", "/device")
Native bcdedit @("/set", $ram, "ramdisksdidevice", "partition=D:")
Native bcdedit @("/set", $ram, "ramdisksdipath", "\OneKeyBackup\boot\boot.sdi")
$boot = NewBcd @("/create", "/d", "OneKeyBackup TW", "/application", "osloader")
foreach ($field in "device", "osdevice") {
  Native bcdedit @("/set", $boot, $field, "ramdisk=[D:]\OneKeyBackup\boot\okb.wim,$ram")
}
foreach ($pair in @(@("path", "\windows\system32\boot\winload.exe"), @("systemroot", "\windows"), @("inherit", "{bootloadersettings}"), @("winpe", "yes"), @("detecthal", "yes"), @("recoveryenabled", "no"))) {
  Native bcdedit @("/set", $boot, $pair[0], $pair[1])
}
Native bcdedit @("/displayorder", $boot, "/addlast")
Native bcdedit @("/timeout", "20")
Native bcdedit @("/set", "{bootmgr}", "displaybootmenu", "yes")

$systemId = (& C:\test\okb-windows.exe --identity C).Trim()
$dataId = (& C:\test\okb-windows.exe --identity D).Trim()
if (-not $systemId -or -not $dataId) { throw "Partition identity absent" }
@("[OKB]", "SystemPartition=$systemId", "DataPartition=$dataId", "BootId=$boot", "RamdiskId=$ram") | Set-Content "$root\config.ini" -Encoding ASCII
Native reagentc @("/info")
"PREPARED_WIN7_R6"
