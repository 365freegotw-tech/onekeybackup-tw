@echo off
setlocal
if not exist D:\ (echo D drive is required. See https://keelungit.com/partition-tw/ & exit /b 1)
if exist C:\grldr if exist D:\OneKeyBackup\boot\boot.ini.original exit /b 0
if not exist D:\OneKeyBackup\boot mkdir D:\OneKeyBackup\boot
if errorlevel 1 exit /b 1
for %%F in (grldr menu.lst vmlinuz-i686 initramfs-i686.gz) do (
  copy /y "%~dp0%%F" "D:\OneKeyBackup\boot\%%F" >nul
  if errorlevel 1 exit /b 1
)
echo Installing the offline boot entry. Type n if asked to reboot now.
"%~dp0okb-xp-setup.exe"
if errorlevel 1 (
  echo C and D must be NTFS, labeled OKB_SYSTEM and OKB_DATA, with enough D free space.
  exit /b 1
)
bootcfg /timeout 15
if errorlevel 1 exit /b 1
exit /b 0
