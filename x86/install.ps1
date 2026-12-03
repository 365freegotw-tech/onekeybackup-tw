# OneKeyBackup TW x86 install selector — keelungIT — MIT
$ErrorActionPreference='Stop'
# Resolve this script in its own scope, including PowerShell 2 on Windows 7.
$okbScriptDir=Split-Path -Parent $MyInvocation.MyCommand.Path
$os=(Get-WmiObject Win32_OperatingSystem).Version
if($os -like '6.1.*'){
 & (Join-Path $okbScriptDir 'install-win7.ps1')
}else{
 & (Join-Path $okbScriptDir 'install-win10.ps1')
}
