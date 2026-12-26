@echo off
setlocal EnableDelayedExpansion

:: =========================================================================
:: OpenXR 3DoF Lock - installer
:: =========================================================================
:: Installs system-wide:
::   - Files:      C:\Program Files\OpenXR3DoFLock
::   - Registry:   HKLM\SOFTWARE\Khronos\OpenXR\1\ApiLayers\Implicit
::                 HKLM\SOFTWARE\WOW6432Node\Khronos\OpenXR\1\ApiLayers\Implicit (32-bit games)
::   - Also cleans up the old HKCU entry from the previous zip installer.
::
:: Needs administrator privileges - a UAC prompt will appear.
:: =========================================================================

set "SRC=%~dp0"
set "DST=%ProgramFiles%\OpenXR3DoFLock"
set "JSON=%DST%\XR_APILAYER_NOVENDOR_3DOF_LOCK.json"
set "REGKEY64=SOFTWARE\Khronos\OpenXR\1\ApiLayers\Implicit"
set "REGKEY32=SOFTWARE\WOW6432Node\Khronos\OpenXR\1\ApiLayers\Implicit"

:: Self-elevate if not already admin
net session >nul 2>&1
if errorlevel 1 (
    echo Requesting administrator privileges...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

echo.
echo Installing OpenXR 3DoF Lock
echo   Target: %DST%
echo.

:: Stop any running panel so files aren't locked
taskkill /IM panel.exe /F >nul 2>nul

if not exist "%DST%" mkdir "%DST%"

copy /Y "%SRC%XR_APILAYER_NOVENDOR_3DOF_LOCK.dll"  "%DST%\" >nul || goto :err
copy /Y "%SRC%XR_APILAYER_NOVENDOR_3DOF_LOCK.json" "%DST%\" >nul || goto :err
copy /Y "%SRC%panel.exe"                           "%DST%\" >nul || goto :err

:: Register system-wide (64-bit and 32-bit views)
reg add "HKLM\%REGKEY64%" /v "%JSON%" /t REG_DWORD /d 0 /f >nul || goto :err
reg add "HKLM\%REGKEY32%" /v "%JSON%" /t REG_DWORD /d 0 /f >nul 2>nul

:: Clean up the old HKCU entry from the previous zip installer
reg delete "HKCU\%REGKEY64%" /v "%USERPROFILE%\AppData\Local\OpenXR3DoFLock\XR_APILAYER_NOVENDOR_3DOF_LOCK.json" /f >nul 2>nul
reg delete "HKCU\%REGKEY32%" /v "%USERPROFILE%\AppData\Local\OpenXR3DoFLock\XR_APILAYER_NOVENDOR_3DOF_LOCK.json" /f >nul 2>nul
if exist "%USERPROFILE%\AppData\Local\OpenXR3DoFLock" rmdir /S /Q "%USERPROFILE%\AppData\Local\OpenXR3DoFLock" 2>nul

echo.
echo Installed successfully.
echo   Layer:      %JSON%
echo   Registry:   HKLM (64-bit + 32-bit views)
echo.
echo Next:
echo   1. Virtual Desktop Streamer -^> select VDXR as OpenXR runtime
echo      (or SteamVR -^> Settings -^> OpenXR -^> API Layers -^> check the layer)
echo   2. Start panel.exe (launching now)
echo   3. Start any OpenXR game
echo   4. Press Ctrl+Alt+F11 to lock / unlock head position
echo.
echo Note: this layer is unsigned. Disable it (uninstall.bat) before
echo launching anti-cheat-protected games.
echo.

explorer.exe "%DST%\panel.exe"
exit /b 0

:err
echo.
echo Install failed. Close any OpenXR application and try again.
exit /b 1
