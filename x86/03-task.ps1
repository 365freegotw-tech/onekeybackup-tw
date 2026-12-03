# OneKeyBackup TW x86 Windows-side launcher (Win7-compatible PowerShell syntax).
param([ValidateSet('backup','restore')][string]$Action,[string]$Id,[int]$Index=1,[switch]$Reboot)
$ErrorActionPreference='Stop'
$exe='C:\test\okb-windows.exe'
if($Action -eq 'backup'){
 $args=@('backup')
 if($Id){$args+=$Id}
}else{
 $args=@('restore',[string]$Index)
 if($Id){$args+=$Id}
}
if($Reboot){$args+='--reboot'}
& $exe @args
if($LASTEXITCODE -ne 0){throw "okb-windows.exe exited $LASTEXITCODE"}
