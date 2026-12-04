@echo off
setlocal EnableExtensions
set "ROOT=%~dp0"
if not exist "%ROOT%tools" mkdir "%ROOT%tools"
if not exist "%ROOT%tools\archives" mkdir "%ROOT%tools\archives"
if /I "%~1"=="espflash" goto flash
set "GCC_ZIP=%ROOT%tools\archives\xtensa-esp-elf-14.2.0_20260121-x86_64-w64-mingw32.zip"
certutil -hashfile "%GCC_ZIP%" SHA256 2>nul | findstr /I /C:"82cbe0353c2e7c96acc8755c854aaa2d93d346c6a378fc692e60b3912c560108" >nul
if errorlevel 1 curl.exe -fL --retry 3 -C - -o "%GCC_ZIP%" "https://github.com/espressif/crosstool-NG/releases/download/esp-14.2.0_20260121/xtensa-esp-elf-14.2.0_20260121-x86_64-w64-mingw32.zip"
if errorlevel 1 exit /b 1
certutil -hashfile "%GCC_ZIP%" SHA256 | findstr /I /C:"82cbe0353c2e7c96acc8755c854aaa2d93d346c6a378fc692e60b3912c560108" >nul
if errorlevel 1 (echo Xtensa archive SHA256 mismatch & exit /b 1)
if not exist "%ROOT%tools\xtensa" mkdir "%ROOT%tools\xtensa"
tar.exe -xf "%GCC_ZIP%" -C "%ROOT%tools\xtensa"
if errorlevel 1 exit /b 1
:flash
set "FLASH_ZIP=%ROOT%tools\archives\espflash-v4.7.0-windows.zip"
certutil -hashfile "%FLASH_ZIP%" SHA256 2>nul | findstr /I /C:"2b10333e4f4f1a26024259b0cc1942ba17f27b3c530621c6111f4c10ac70213e" >nul
if errorlevel 1 curl.exe -fL --retry 3 -C - -o "%FLASH_ZIP%" "https://github.com/esp-rs/espflash/releases/download/v4.7.0/espflash-x86_64-pc-windows-msvc.zip"
if errorlevel 1 exit /b 1
certutil -hashfile "%FLASH_ZIP%" SHA256 | findstr /I /C:"2b10333e4f4f1a26024259b0cc1942ba17f27b3c530621c6111f4c10ac70213e" >nul
if errorlevel 1 (echo espflash archive SHA256 mismatch & exit /b 1)
if not exist "%ROOT%tools\espflash" mkdir "%ROOT%tools\espflash"
tar.exe -xf "%FLASH_ZIP%" -C "%ROOT%tools\espflash"
if errorlevel 1 exit /b 1
echo Tools extracted under "%ROOT%tools"
