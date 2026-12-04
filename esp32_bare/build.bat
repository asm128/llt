@echo off
setlocal EnableExtensions EnableDelayedExpansion
set "ROOT=%~dp0"
if not defined JEN_EXE set "JEN_EXE=jen.exe"
if not exist "%ROOT%build" mkdir "%ROOT%build"
"%JEN_EXE%" -f "%ROOT%build.json" "{tools.cc}|{tools.image}|{files.source}|{files.link}|{files.elf}|{files.map}|{files.bin}|{args.common}|{args.release}|{args.image}" > "%ROOT%build\resolved.txt"
if errorlevel 1 exit /b 1
for /f "usebackq tokens=1-10 delims=|" %%A in ("%ROOT%build\resolved.txt") do (
  set "CC=%%A"
  set "IMAGE_TOOL=%%B"
  set "SOURCE=%%C"
  set "LINK=%%D"
  set "ELF=%%E"
  set "MAP=%%F"
  set "BIN=%%G"
  set "COMMON=%%H"
  set "RELEASE=%%I"
  set "IMAGE_ARGS=%%J"
)
if not defined CC (echo JEN did not resolve build.json & exit /b 1)
if defined ESP32_CC set "CC=%ESP32_CC%"
if defined ESPFLASH_EXE set "IMAGE_TOOL=%ESPFLASH_EXE%"
"%CC%" %COMMON% %RELEASE% "-Wl,-T,%ROOT%%LINK%" "-Wl,-Map,%ROOT%%MAP%" -o "%ROOT%%ELF%" "%ROOT%%SOURCE%"
if errorlevel 1 exit /b 1
"%IMAGE_TOOL%" %IMAGE_ARGS% "%ROOT%%ELF%" "%ROOT%%BIN%"
if errorlevel 1 exit /b 1
for %%F in ("%ROOT%%BIN%") do echo Image: %%~fF ^(%%~zF bytes^)
certutil -hashfile "%ROOT%%BIN%" SHA256
