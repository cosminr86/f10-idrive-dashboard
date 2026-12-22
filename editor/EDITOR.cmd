@echo off
rem Editor in which you drag the values of the dashboard onto the car. Opens in the browser.
cd /d "%~dp0.."
python -B editor\editor.py
if errorlevel 1 (pause & exit /b 1)
start "" "editor\EDITOR.html"
