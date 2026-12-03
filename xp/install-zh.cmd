@echo off
setlocal
if not exist D:\ (echo 需要 D 槽。請參考 https://keelungit.com/partition-tw/ & exit /b 1)
if exist C:\grldr if exist D:\OneKeyBackup\boot\boot.ini.original exit /b 0
if not exist D:\OneKeyBackup\boot mkdir D:\OneKeyBackup\boot
if errorlevel 1 exit /b 1
for %%F in (grldr menu.lst vmlinuz-i686 initramfs-i686.gz) do (
  copy /y "%~dp0%%F" "D:\OneKeyBackup\boot\%%F" >nul
  if errorlevel 1 exit /b 1
)
echo 正在安裝離線開機項。若詢問是否立即重開機，請輸入 n。
"%~dp0okb-xp-setup.exe"
if errorlevel 1 (
  echo C 和 D 都須為 NTFS，標籤為 OKB_SYSTEM 和 OKB_DATA，且 D 槽空間足夠。
  exit /b 1
)
bootcfg /timeout 15
if errorlevel 1 exit /b 1
exit /b 0
