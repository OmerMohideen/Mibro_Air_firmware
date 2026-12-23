@echo off
setlocal EnableDelayedExpansion
title Mibro Air - status
if not defined JLINK set "JLINK=A:\Program Files\SEGGER\JLink_V1016\JLink.exe"
if not exist "%JLINK%" set "JLINK=%ProgramFiles%\SEGGER\JLink\JLink.exe"
set "OUT=C:\Users\Public\mibro\status"
if not exist "%JLINK%" (
  echo Could not find "%JLINK%"
  echo Install the J-Link software, or set JLINK to the full path of JLink.exe first.
  pause
  exit /b 1
)
if not exist "%OUT%" mkdir "%OUT%"
echo This only READS the watch and changes nothing. It shows why the original stayed.
echo Do not switch the supply off before this. Leave the watch as it is, screen on.
echo.
> "%OUT%\ask.jlink" echo halt
>>"%OUT%\ask.jlink" echo regs
>>"%OUT%\ask.jlink" echo mem32 0x2003DF00 4
>>"%OUT%\ask.jlink" echo mem32 0x2003E4A4 4
>>"%OUT%\ask.jlink" echo mem32 0x2003FFD0 C
>>"%OUT%\ask.jlink" echo mem32 0x41200000 1
>>"%OUT%\ask.jlink" echo mem32 0x400E00D4 1
>>"%OUT%\ask.jlink" echo mem32 0x400E00EC 1
>>"%OUT%\ask.jlink" echo mem32 0x400E0018 1
>>"%OUT%\ask.jlink" echo mem32 0x400E0058 1
>>"%OUT%\ask.jlink" echo mem32 0x40000084 1
>>"%OUT%\ask.jlink" echo mem32 0x40001010 1
>>"%OUT%\ask.jlink" echo mem32 0x40001070 4
>>"%OUT%\ask.jlink" echo mem32 0x00023494 1
>>"%OUT%\ask.jlink" echo mem32 0x2002B08C 1
>>"%OUT%\ask.jlink" echo mem32 0x2002BD0C 2
>>"%OUT%\ask.jlink" echo mem32 0x2002B358 1
>>"%OUT%\ask.jlink" echo mem32 0x20037CB0 2
>>"%OUT%\ask.jlink" echo mem32 0x2003E500 40
>>"%OUT%\ask.jlink" echo mem32 0x51000000 10
>>"%OUT%\ask.jlink" echo g
>>"%OUT%\ask.jlink" echo exit
set "NAME=%RANDOM%"
for %%K in (1 2 3) do (
  call :look %%K
  ping -n 4 127.0.0.1 >nul
)
echo.
if "%MARK%"=="4D594F53" (
  echo RUNNING NOW: my system.
  goto end
)
if not "%HOOK%"=="FD3CF01A" (
  echo RUNNING NOW: the original, WITHOUT my starter. The watch started the old copy.
  goto end
)
echo RUNNING NOW: the original, with my starter in it. The starter says:
if "%ST%"=="00000000" echo   0 = still waiting
if "%ST%"=="00000001" echo   1 = stays in the original, because of the button or the Original choice
if "%ST%"=="00000002" echo   2 = stays in the original, because my system stopped early three times
if "%ST%"=="00000003" echo   3 = found no good copy of my system, code %WHY%
if "%ST%"=="00000004" echo   4 = started my system, but it is not running
:end
echo.
echo Logs are in %OUT%.
pause
exit /b
:look
set "TRY=0"
:again
set /a TRY+=1
"%JLINK%" -device CORTEX-M4 -if SWD -speed 1000 -autoconnect 1 -CommandFile "%OUT%\ask.jlink" > "%OUT%\%NAME%_%1.txt" 2>&1
set "ST="
for /f "tokens=3,6" %%A in ('findstr /b /c:"2003DF00 = " "%OUT%\%NAME%_%1.txt"') do (
  set "ST=%%A"
  set "WHY=%%B"
)
if not defined ST if %TRY% LSS 10 (
  ping -n 2 127.0.0.1 >nul
  goto again
)
set "HOOK="
set "PORT="
set "MARK="
for /f "tokens=3" %%A in ('findstr /b /c:"00023494 = " "%OUT%\%NAME%_%1.txt"') do set "HOOK=%%A"
for /f "tokens=3" %%A in ('findstr /b /c:"41200000 = " "%OUT%\%NAME%_%1.txt"') do set "PORT=%%A"
for /f "tokens=4" %%A in ('findstr /b /c:"20037CB0 = " "%OUT%\%NAME%_%1.txt"') do set "MARK=%%A"
echo Look %1: state %ST%, starter %HOOK%, buttons %PORT%, mark %MARK%
exit /b
