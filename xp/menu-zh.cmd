@echo off
setlocal
cd /d "%~dp0.."
call "%~dp0install-zh.cmd"
if errorlevel 1 goto failed
:menu
cls
echo OneKeyBackup TW XP32 簡易版
echo 1 備份（建立新時間點）
echo 2 還原到某個時間點
echo 3 看已有的時間點
echo 4 結束
set "answer="
set /p "answer=請輸入 1 到 4："
if "%answer%"=="1" goto backup
if "%answer%"=="2" goto restore
if "%answer%"=="3" goto list
if "%answer%"=="4" exit /b 0
goto menu
:backup
call "%~dp0action-zh.cmd" backup
pause
goto menu
:restore
call "%~dp0action-zh.cmd" restore
pause
goto menu
:list
call "%~dp0action-zh.cmd" list
pause
goto menu
:failed
echo 安裝未完成，請查看上面的原因。
pause
exit /b 1
