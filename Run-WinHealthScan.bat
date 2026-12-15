@echo off
:: Launches WinHealthScan.ps1 as Administrator, bypassing the execution policy for this run only.
:: Any arguments are passed through, e.g.:  Run-WinHealthScan.bat -Days 30 -Deep

net session >nul 2>&1
if %errorlevel% neq 0 (
    echo Requesting administrator rights...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -ArgumentList '%*' -Verb RunAs"
    exit /b
)

powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0WinHealthScan.ps1" %*
echo.
pause
