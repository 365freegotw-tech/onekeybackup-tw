@echo off
setlocal
if not exist C:\grldr (echo Offline environment is not installed. & exit /b 1)
if /i "%~1"=="backup" goto backup
if /i "%~1"=="restore" goto restore
if /i "%~1"=="list" goto list
exit /b 2
:backup
echo The computer will restart. Choose OneKeyBackup TW XP32 at boot, then 1 Backup.
echo This can take 10 to 60 minutes. Do not power off.
set "expected=BACKUP"
goto confirm
:restore
echo The computer will restart. Choose OneKeyBackup TW XP32 at boot.
echo Choose 2 to list points, then 3 to restore. Enter RESTORE offline to erase C.
echo This can take 10 to 60 minutes. Do not power off.
set "expected=RESTORE"
goto confirm
:list
echo The computer will restart. Choose OneKeyBackup TW XP32 at boot, then 2 to list.
echo Choose 4 to return to Windows.
set "expected=LIST"
:confirm
set "answer="
set /p "answer=Type %expected% to restart: "
if not "%answer%"=="%expected%" (echo Cancelled. & exit /b 0)
shutdown /r /t 0
exit /b %errorlevel%
