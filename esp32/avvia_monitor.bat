@echo off
rem Avvia il monitor come amministratore (serve per temperatura CPU e ventole).
net session >nul 2>&1
if errorlevel 1 (
  powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)
cd /d "%~dp0"
".venv\Scripts\python.exe" pc_monitor.py
pause
