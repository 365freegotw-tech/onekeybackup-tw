@echo off
setlocal
ver | find "5.1." >nul
if not errorlevel 1 goto xp_utf8
chcp 950 >nul
cd /d "%~dp0"
set "arch=x86"
ver | find "5.1." >nul && set "arch=xp"
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "arch=x64"
if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "arch=x64"
if "%arch%"=="xp" goto xp_install
fltmc >nul 2>&1
if errorlevel 1 (
  powershell.exe -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0OneKeyBackup.ps1" -Arch %arch% -Action install
if errorlevel 1 goto failed
if not exist D:\OneKeyBackup\config.ini goto failed
:menu
cls
echo OneKeyBackup TW  簡易版
echo.
echo 1 備份（建立新時間點）
echo 2 還原到某個時間點
echo 3 看已有的時間點
echo 4 結束
echo.
set "answer="
set /p "answer=請輸入 1～4："
if "%answer%"=="1" goto backup
if "%answer%"=="2" goto restore
if "%answer%"=="3" goto list
if "%answer%"=="4" exit /b 0
goto menu
:backup
if "%arch%"=="xp" goto xp_backup
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0OneKeyBackup.ps1" -Arch %arch% -Action backup
pause
goto menu
:restore
if "%arch%"=="xp" goto xp_restore
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0OneKeyBackup.ps1" -Arch %arch% -Action restore
pause
goto menu
:list
if "%arch%"=="xp" goto xp_list
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0OneKeyBackup.ps1" -Arch %arch% -Action list
pause
goto menu
:xp_install
call "%~dp0xp\install.cmd"
if errorlevel 1 goto failed
goto menu
:xp_backup
call "%~dp0xp\action.cmd" backup
pause
goto menu
:xp_restore
call "%~dp0xp\action.cmd" restore
pause
goto menu
:xp_list
call "%~dp0xp\action.cmd" list
pause
goto menu
:failed
echo 安裝未完成。請先看上面的原因。
pause
exit /b 1

:xp_utf8
call "%~dp0xp\menu.cmd"
exit /b %errorlevel%
