@echo off
setlocal
set "DST=%LOCALAPPDATA%\OpenXR3DoFLock"
taskkill /IM panel.exe /F >nul 2>nul
reg delete "HKCU\Software\Khronos\OpenXR\1\ApiLayers\Implicit" /v "%DST%\XR_APILAYER_NOVENDOR_3DOF_LOCK.json" /f >nul 2>nul
if exist "%DST%" rmdir /S /Q "%DST%"
echo Uninstalled.