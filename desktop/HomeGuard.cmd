@echo off
setlocal
title HomeGuard
cd /d "%~dp0backend"
if not exist node_modules\.bin\tsc.cmd (
  call npm.cmd ci --silent
  if errorlevel 1 goto failed
)
call npm.cmd run --silent build
if errorlevel 1 goto failed
node dist/cli/main.js menu
if not errorlevel 1 exit /b 0
:failed
pause
exit /b 1
