@echo off
setlocal
if not exist C:\grldr (echo 離線環境尚未安裝。 & exit /b 1)
if /i "%~1"=="backup" goto backup
if /i "%~1"=="restore" goto restore
if /i "%~1"=="list" goto list
exit /b 2
:backup
echo 電腦即將重開。開機時選 OneKeyBackup TW XP32，再選 1 備份。
echo 預估需 10 到 60 分鐘，期間不要關機。
set "expected=BACKUP"
goto confirm
:restore
echo 電腦即將重開。開機時選 OneKeyBackup TW XP32。
echo 先選 2 查看時間點，再選 3 還原；離線確認時輸入 RESTORE 才會覆蓋 C 槽。
echo 預估需 10 到 60 分鐘，期間不要關機。
set "expected=RESTORE"
goto confirm
:list
echo 電腦即將重開。開機時選 OneKeyBackup TW XP32，再選 2 查看時間點。
echo 查看完畢選 4 回到 Windows。
set "expected=LIST"
:confirm
set "answer="
set /p "answer=確認重開機請輸入 %expected%："
if not "%answer%"=="%expected%" (echo 已取消。 & exit /b 0)
shutdown /r /t 0
exit /b %errorlevel%
