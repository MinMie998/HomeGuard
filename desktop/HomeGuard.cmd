@echo off
setlocal
cd /d "%~dp0backend"
if not exist node_modules\.bin\tsc.cmd (
  call npm.cmd ci
  if errorlevel 1 goto done
)
call npm.cmd run build
if errorlevel 1 goto done
pwsh.exe -NoProfile -File "%~dp0menu.ps1"
:done
pause
