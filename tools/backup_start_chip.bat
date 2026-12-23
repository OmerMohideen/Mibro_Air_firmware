@echo off
setlocal EnableDelayedExpansion
title Mibro start chip backup
rem Only halts the watch and READS. It has no write, erase or flash commands.

rem Every run gets its own new folder, so an earlier backup is never overwritten.
set "RUN=1"
:pick
set "OUT=C:\Users\Public\mibro\backup_%RUN%"
if exist "%OUT%" (
  set /a RUN+=1
  goto pick
)
if not defined JLINK set "JLINK=A:\Program Files\SEGGER\JLink_V1016\JLink.exe"
if not exist "%JLINK%" set "JLINK=%ProgramFiles%\SEGGER\JLink\JLink.exe"

if not exist "%JLINK%" (
  echo Could not find "%JLINK%"
  echo Install the J-Link software, or set JLINK to the full path of JLink.exe first.
  pause
  exit /b 1
)
mkdir "%OUT%"

set "HEX=0123456789ABCDEF"
set "FAILED="

for %%P in (a b) do (
  if not defined FAILED (
    set "LIST="
    for /L %%N in (0,1,31) do if not defined FAILED call :block %%P %%N
    if not defined FAILED copy /b !LIST! "%OUT%\flash_%%P.bin" >nul
  )
)

echo.
if defined FAILED (
  echo STOPPED at block %FAILED%. The logs are saved.
  goto end
)
fc /b "%OUT%\flash_a.bin" "%OUT%\flash_b.bin" > "%OUT%\compare.txt"
if errorlevel 1 (
  echo Both copies were read, but they are NOT identical. Run it again.
) else (
  echo SUCCESS: two identical copies were read.
)

:end
echo Files are in %OUT%
echo Switch the watch supply off and on once.
pause
exit /b

:block
set /a "HI=%2/2, LO=(%2%%2)*8, NUM=100+%2"
set "ADDR=0x120!HEX:~%HI%,1!%LO%000"
set "NAME=%1_%NUM:~1%"
set "BIN=%OUT%\%NAME%.bin"
set "LOG=%OUT%\%NAME%.txt"
set "CMD=%OUT%\read.jlink"
> "%CMD%" echo halt
>>"%CMD%" echo mem32 0x12003000 1
>>"%CMD%" echo savebin %BIN% %ADDR% 0x8000
>>"%CMD%" echo mem32 0x12003000 1
>>"%CMD%" echo exit
set "TRY=0"

:again
set /a TRY+=1
echo Copy %1, block %2 of 31, try %TRY%
if exist "%BIN%" del /q "%BIN%"
"%JLINK%" -device CORTEX-M4 -if SWD -speed 1000 -autoconnect 1 -CommandFile "%CMD%" > "%LOG%" 2>&1
set "SIZE=0"
if exist "%BIN%" for %%F in ("%BIN%") do set "SIZE=%%~zF"
set "GOOD=0"
for /f %%C in ('findstr /c:"12003000 = 20038AF0" "%LOG%" ^| find /c /v ""') do set "GOOD=%%C"
if "%SIZE%"=="32768" if "%GOOD%"=="2" goto done
if %TRY% LSS 8 (
  ping -n 2 127.0.0.1 >nul
  goto again
)
set "FAILED=%NAME%"
exit /b

:done
if defined LIST (set "LIST=!LIST!+%BIN%") else (set "LIST=%BIN%")
exit /b
