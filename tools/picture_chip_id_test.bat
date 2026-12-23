@echo off
setlocal EnableDelayedExpansion
title Mibro memory chip ID test
if not defined JLINK set "JLINK=A:\Program Files\SEGGER\JLink_V1016\JLink.exe"
if not exist "%JLINK%" set "JLINK=%ProgramFiles%\SEGGER\JLink\JLink.exe"
set "OUT=C:\Users\Public\mibro\idtest"
if not exist "%JLINK%" (
  echo Could not find "%JLINK%"
  echo Install the J-Link software, or set JLINK to the full path of JLink.exe first.
  pause
  exit /b 1
)
if not exist "%OUT%" mkdir "%OUT%"

echo This test asks the watch's 8MB memory chip for its ID.
echo It makes these temporary changes, then puts them back:
echo   1. pauses the watchdog timer        (0x400E0024, bit 27)
echo   2. selects the 8MB chip             (0x40000084, bit 7)
echo   3. sends the read-ID command 9F     (controller at 0x51000000)
echo It sends no erase or write command to either flash chip.
echo.
set "ANSWER="
set /p "ANSWER=Type YES to run it: "
if /i not "%ANSWER%"=="YES" (
  echo Cancelled. Nothing was changed.
  pause
  exit /b
)

rem ---- Step 1: read only ----
> "%OUT%\read.jlink" echo halt
for %%A in (40000004 400E0024 40000084 40001010 4000101C 51000008) do >>"%OUT%\read.jlink" echo mem32 0x%%A 1
>>"%OUT%\read.jlink" echo exit
set "TRY=0"

:read
set /a TRY+=1
echo Step 1, try %TRY%
"%JLINK%" -device CORTEX-M4 -if SWD -speed 1000 -autoconnect 1 -CommandFile "%OUT%\read.jlink" > "%OUT%\step1.txt" 2>&1
for %%A in (40000004 400E0024 40000084 40001010 51000008) do (
  set "V_%%A="
  for /f "tokens=3" %%V in ('findstr /b /c:"%%A = " "%OUT%\step1.txt"') do set "V_%%A=%%V"
)
if defined V_40000004 if defined V_400E0024 if defined V_40000084 if defined V_40001010 if defined V_51000008 goto check
if %TRY% LSS 15 (
  ping -n 2 127.0.0.1 >nul
  goto read
)
echo Could not read the watch. Nothing was changed.
goto end

:check
if /i not "%V_40000004%"=="10A16621" (
  echo Unexpected chip. Nothing was changed.
  goto end
)
set /a "CLKOFF=0x%V_40001010% & 1, BUSY=0x%V_51000008% & 1"
if not "%CLKOFF%%BUSY%"=="00" (
  echo Memory controller is off or busy. Nothing was changed. Run this again with the screen on.
  goto end
)
set /a "NEWWD=0x%V_400E0024% | 0x08000000, NEWSEL=0x%V_40000084% | 0x80"
call :hex %NEWWD% WD
call :hex %NEWSEL% SEL

rem ---- Step 2: ask for the ID twice, then put the settings back ----
set "C=%OUT%\id.jlink"
> "%C%" echo halt
>>"%C%" echo mem32 0x51000000 C
>>"%C%" echo w4 0x400E0024 0x%WD%
>>"%C%" echo w4 0x40000084 0x%SEL%
for %%I in (1 2) do (
  >>"%C%" echo w4 0x51000010 0x9F000000
  >>"%C%" echo w4 0x51000014 0x0
  >>"%C%" echo w4 0x51000020 0x0
  >>"%C%" echo w4 0x5100000C 0x2001
  >>"%C%" echo sleep 5
  >>"%C%" echo mem32 0x51000004 1
  >>"%C%" echo mem32 0x51000018 1
  >>"%C%" echo w4 0x51000004 0x1
)
>>"%C%" echo w4 0x40000084 0x%V_40000084%
>>"%C%" echo w4 0x400E0024 0x%V_400E0024%
>>"%C%" echo mem32 0x40000084 1
>>"%C%" echo mem32 0x400E0024 1
>>"%C%" echo exit
echo Step 2, asking for the ID
"%JLINK%" -device CORTEX-M4 -if SWD -speed 1000 -autoconnect 1 -CommandFile "%C%" > "%OUT%\step2.txt" 2>&1
echo.
echo Answers from the chip:
findstr /b /c:"51000018 = " "%OUT%\step2.txt"
if errorlevel 1 echo   none

:end
echo.
echo Logs are in %OUT%
echo Switch the watch supply off and on once.
pause
exit /b

:hex
set "N=%1"
set "H="
set "D=0123456789ABCDEF"
for /L %%K in (1,1,8) do (
  set /a "Q=N & 15, N=N>>4"
  for %%Q in (!Q!) do set "H=!D:~%%Q,1!!H!"
)
set "%2=%H%"
exit /b
