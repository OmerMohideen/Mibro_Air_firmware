@echo off
setlocal EnableDelayedExpansion
title Mibro start-up code copy - read only
if not defined JLINK set "JLINK=A:\Program Files\SEGGER\JLink_V1016\JLink.exe"
if not exist "%JLINK%" set "JLINK=%ProgramFiles%\SEGGER\JLink\JLink.exe"
if not exist "%JLINK%" (
  echo Could not find "%JLINK%"
  echo Install the J-Link software, or set JLINK to the full path of JLink.exe first.
  pause
  exit /b 1
)
echo This copies the chip's built-in start-up code, twice, to see
echo exactly how the watch chooses what to start.
echo It only stops the watch and READS. It writes nothing anywhere on the watch.
echo Turn the watch screen ON first. The screen will freeze. That is normal.
echo.
pause

set "RUN=1"
:pick
set "OUT=C:\Users\Public\mibro\rom_%RUN%"
if exist "%OUT%" (
  set /a RUN+=1
  goto pick
)
mkdir "%OUT%"
set "HEX=0123456789ABCDEF"
set "MISSED="
set "DIFF="
set "GOT=0"
for /L %%N in (0,1,7) do call :block %%N
echo.
echo Blocks copied: %GOT% of 8
if defined MISSED echo Not readable:%MISSED%
if defined DIFF echo The two copies differ in:%DIFF%
if %GOT% GEQ 2 if not defined DIFF echo SUCCESS.
echo Files are in %OUT%
echo Now switch the watch supply off and on once.
pause
exit /b

:block
set /a "HI=%1/2, LO=(%1%%2)*8"
set "ADDR=0x080!HEX:~%HI%,1!%LO%000"
set "CMD=%OUT%\r%1.jlink"
set "LOG=%OUT%\r%1.txt"
> "%CMD%" echo halt
>>"%CMD%" echo mem32 0x40000004 1
>>"%CMD%" echo savebin %OUT%\a%1.bin %ADDR% 0x8000
>>"%CMD%" echo savebin %OUT%\b%1.bin %ADDR% 0x8000
>>"%CMD%" echo mem32 0x40000004 1
>>"%CMD%" echo exit
set "TRY=0"
:again
set /a TRY+=1
echo Block %1, try %TRY%
if exist "%OUT%\a%1.bin" del /q "%OUT%\a%1.bin"
if exist "%OUT%\b%1.bin" del /q "%OUT%\b%1.bin"
"%JLINK%" -device CORTEX-M4 -if SWD -speed 1000 -autoconnect 1 -CommandFile "%CMD%" > "%LOG%" 2>&1
set "GOOD=0"
for /f %%C in ('findstr /c:"40000004 = 10A16621" "%LOG%" ^| find /c /v ""') do set "GOOD=%%C"
set "S=0"
if exist "%OUT%\b%1.bin" for %%F in ("%OUT%\b%1.bin") do set "S=%%~zF"
if "%GOOD%"=="2" if "%S%"=="32768" goto compare
if %TRY% LSS 8 (
  ping -n 2 127.0.0.1 >nul
  goto again
)
set "MISSED=%MISSED% %1"
exit /b
:compare
fc /b "%OUT%\a%1.bin" "%OUT%\b%1.bin" >nul
if errorlevel 1 (set "DIFF=%DIFF% %1") else (set /a GOT+=1)
exit /b
