@echo off
setlocal EnableDelayedExpansion

set "DST=%ProgramFiles%\OpenXR3DoFLock"
set "JSON=%DST%\XR_APILAYER_NOVENDOR_3DOF_LOCK.json"
set "REGKEY64=SOFTWARE\Khronos\OpenXR\1\ApiLayers\Implicit"
set "REGKEY32=SOFTWARE\WOW6432Node\Khronos\OpenXR\1\ApiLayers\Implicit"

net session >nul 2>&1
if errorlevel 1 (
    echo Requesting administrator privileges...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

taskkill /IM panel.exe /F >nul 2>nul

:: HKLM entries
reg delete "HKLM\%REGKEY64%" /v "%JSON%" /f >nul 2>nul
reg delete "HKLM\%REGKEY32%" /v "%JSON%" /f >nul 2>nul

:: Old HKCU entries from previous zip installer (belt and suspenders)
reg delete "HKCU\%REGKEY64%" /v "%USERPROFILE%\AppData\Local\OpenXR3DoFLock\XR_APILAYER_NOVENDOR_3DOF_LOCK.json" /f >nul 2>nul
reg delete "HKCU\%REGKEY32%" /v "%USERPROFILE%\AppData\Local\OpenXR3DoFLock\XR_APILAYER_NOVENDOR_3DOF_LOCK.json" /f >nul 2>nul

:: Files
if exist "%DST%" rmdir /S /Q "%DST%" 2>nul
if exist "%USERPROFILE%\AppData\Local\OpenXR3DoFLock" rmdir /S /Q "%USERPROFILE%\AppData\Local\OpenXR3DoFLock" 2>nul

echo Uninstalled.
exit /b 0