@echo off
setlocal EnableDelayedExpansion
title Mibro 8MB memory chip backup
if not defined JLINK set "JLINK=A:\Program Files\SEGGER\JLink_V1016\JLink.exe"
if not exist "%JLINK%" set "JLINK=%ProgramFiles%\SEGGER\JLink\JLink.exe"
if not exist "%JLINK%" (
  echo Could not find "%JLINK%"
  echo Install the J-Link software, or set JLINK to the full path of JLink.exe first.
  pause
  exit /b 1
)

echo This copies the watch's 8MB memory chip twice, then compares the copies.
echo Until the next power off, it makes these temporary changes:
echo   1. pauses the watchdog timer
echo   2. selects the 8MB chip
echo   3. stops the watch's program and parks it in an empty loop
echo   4. uses part of the watch's RAM as a copy buffer
echo It only sends the memory chip ID and READ commands. No erase, no write.
echo The screen will freeze. That is normal.
echo.
set "ANSWER="
set /p "ANSWER=Type YES to run it: "
if /i not "%ANSWER%"=="YES" (
  echo Cancelled. Nothing was changed.
  pause
  exit /b
)

set "RUN=1"
:pick
set "OUT=C:\Users\Public\mibro\images_%RUN%"
if exist "%OUT%" (
  set /a RUN+=1
  goto pick
)
mkdir "%OUT%"
pushd "%OUT%"
set "D=0123456789ABCDEF"

rem ---- Step 1: read only ----
> read.jlink echo halt
for %%A in (40000004 400E0024 40000084 40001010 51000008) do >>read.jlink echo mem32 0x%%A 1
>>read.jlink echo exit
set "TRY=0"
:read
set /a TRY+=1
echo Checking the watch, try %TRY%
"%JLINK%" -device CORTEX-M4 -if SWD -speed 1000 -autoconnect 1 -CommandFile "%OUT%\read.jlink" > step1.txt 2>&1
for %%A in (40000004 400E0024 40000084 40001010 51000008) do (
  set "V_%%A="
  for /f "tokens=3" %%V in ('findstr /b /c:"%%A = " step1.txt') do set "V_%%A=%%V"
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

rem ---- Step 2: short trial, blocks 0 and 1 ----
echo Trial read of two blocks...
call :make t 0 1
"%JLINK%" -device CORTEX-M4 -if SWD -speed 1000 -autoconnect 1 -CommandFile "%OUT%\t.jlink" > t.txt 2>&1
call :idcheck t.txt
if not defined IDOK (
  echo The memory chip did not answer. Stopping.
  goto end
)
set "S0=0"
set "S1=0"
if exist t_000.bin for %%F in (t_000.bin) do set "S0=%%~zF"
if exist t_001.bin for %%F in (t_001.bin) do set "S1=%%~zF"
if not "%S0%%S1%"=="3276832768" (
  echo The trial blocks were not saved. Stopping.
  goto end
)
fc /b t_000.bin t_001.bin >nul
if not errorlevel 1 (
  echo The trial blocks are identical, so the copy method needs checking. Stopping.
  goto end
)

rem ---- Step 3: two full copies ----
for %%P in (a b) do (
  echo Reading copy %%P. This takes several minutes, please wait...
  call :make %%P 0 255
  "%JLINK%" -device CORTEX-M4 -if SWD -speed 1000 -autoconnect 1 -CommandFile "%OUT%\%%P.jlink" > %%P.txt 2>&1
  call :idcheck %%P.txt
  if not defined IDOK echo   Warning: the memory chip stopped answering during copy %%P.
  call :join %%P
)
echo.
if not exist images_a.bin goto incomplete
if not exist images_b.bin goto incomplete
fc /b images_a.bin images_b.bin > compare.txt
if errorlevel 1 (
  echo Both copies were read, but they are NOT identical. Run it again.
) else (
  echo SUCCESS: two identical 8MB copies were read.
)
goto end

:incomplete
echo STOPPED: some blocks are missing. The files and logs are saved.

:end
echo.
echo Files are in %OUT%
echo Switch the watch supply off and on once.
popd
pause
exit /b

rem make  name first last : writes the J-Link command file
:make
(
  echo halt
  echo w4 0x400E0024 0x%WD%
  for /L %%N in (%2,1,%3) do (
    set /a "H=%%N/32, L=(%%N/2) & 15, B=(%%N & 1)*8, NUM=1000+%%N"
    for /f "tokens=1,2" %%X in ("!H! !L!") do set "ADDR=!D:~%%X,1!!D:~%%Y,1!!B!000"
    echo halt
    echo w4 0xE000E180 0xFFFFFFFF
    echo w4 0xE000E184 0xFFFFFFFF
    echo w4 0xE000E010 0x0
    echo w2 0x20028000 0xE7FE
    echo SetPC 0x20028000
    echo w4 0x400E0024 0x%WD%
    echo w4 0x40000084 0x%SEL%
    echo w4 0x51000010 0x0B!ADDR!
    echo w4 0x51000014 0x0
    echo w4 0x51000020 0x20020000
    echo w4 0x5100000C 0x80002801
    echo sleep 20
    echo mem32 0x51000004 1
    echo w4 0x51000004 0x1
    echo savebin %OUT%\%1_!NUM:~1!.bin 0x20020000 0x8000
  )
  echo w4 0x51000010 0x9F000000
  echo w4 0x51000014 0x0
  echo w4 0x51000020 0x0
  echo w4 0x5100000C 0x2001
  echo sleep 5
  echo mem32 0x51000018 1
  echo w4 0x51000004 0x1
  echo w4 0x40000084 0x%V_40000084%
  echo exit
) > %1.jlink
exit /b

:idcheck
set "IDOK="
findstr /b /c:"51000018 = 005E4017" %1 >nul && set "IDOK=1"
exit /b

:join
set "LIST="
for /L %%N in (0,1,255) do (
  set /a "NUM=1000+%%N"
  set "F=%1_!NUM:~1!.bin"
  if not exist !F! exit /b
  if defined LIST (set "LIST=!LIST!+!F!") else (set "LIST=!F!")
)
copy /b !LIST! images_%1.bin >nul
exit /b

:hex
set "N=%1"
set "H="
for /L %%K in (1,1,8) do (
  set /a "Q=N & 15, N=N>>4"
  for %%Q in (!Q!) do set "H=!D:~%%Q,1!!H!"
)
set "%2=%H%"
exit /b
