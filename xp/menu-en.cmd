@echo off
setlocal
chcp 437 >nul
cd /d "%~dp0.."
call "%~dp0install.cmd"
if errorlevel 1 goto failed
:menu
cls
echo OneKeyBackup TW XP32
echo 1 Backup - new time point
echo 2 Restore a time point
echo 3 List time points
echo 4 Exit
set "answer="
set /p "answer=Choose 1-4: "
if "%answer%"=="1" goto backup
if "%answer%"=="2" goto restore
if "%answer%"=="3" goto list
if "%answer%"=="4" exit /b 0
goto menu
:backup
call "%~dp0action.cmd" backup
pause
goto menu
:restore
call "%~dp0action.cmd" restore
pause
goto menu
:list
call "%~dp0action.cmd" list
pause
goto menu
:failed
echo Installation failed. Check the message above.
pause
exit /b 1
