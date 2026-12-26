@echo off
setlocal
set "SRC=%~dp0"
set "DST=%LOCALAPPDATA%\OpenXR3DoFLock"

if not exist "%DST%" mkdir "%DST%"
copy /Y "%SRC%XR_APILAYER_NOVENDOR_3DOF_LOCK.dll"  "%DST%\" >nul
copy /Y "%SRC%XR_APILAYER_NOVENDOR_3DOF_LOCK.json" "%DST%\" >nul
copy /Y "%SRC%panel.exe"                           "%DST%\" >nul

reg add "HKCU\Software\Khronos\OpenXR\1\ApiLayers\Implicit" /v "%DST%\XR_APILAYER_NOVENDOR_3DOF_LOCK.json" /t REG_DWORD /d 0 /f >nul

echo Installed. Starting panel...
if /I not "%~1"=="--no-launch" start "" "%DST%\panel.exe"
exit /b 0