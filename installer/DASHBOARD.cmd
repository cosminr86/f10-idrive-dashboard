@echo off
setlocal
title F10 Dashboard - install on the car
cd /d "%~dp0.."
:menu
echo.
echo   === F10 Dashboard ===
echo   1. Check the car           (read only)
echo   2. Backup                  (read only)
echo   3. Install                 (runs the check and the backup first)
echo   4. Status and logs         (read only)
echo   5. Uninstall
echo   6. Exit
echo.
choice /c 123456 /n /m "Choose [1-6]: "
if errorlevel 6 exit /b 0
if errorlevel 5 set "A=uninstall" & goto run
if errorlevel 4 set "A=status" & goto run
if errorlevel 3 set "A=install" & goto run
if errorlevel 2 set "A=backup" & goto run
set "A=check"
:run
python -B installer\dashboard.py %A%
goto menu
