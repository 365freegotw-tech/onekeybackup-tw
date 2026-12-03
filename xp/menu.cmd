@echo off
setlocal
chcp 950 >nul 2>&1
if not errorlevel 1 goto chinese
chcp 437 >nul
call "%~dp0menu-en.cmd"
exit /b %errorlevel%
:chinese
call "%~dp0menu-zh.cmd"
exit /b %errorlevel%
