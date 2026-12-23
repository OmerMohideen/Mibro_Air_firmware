"""Packs the start chip writer into the install and go-back scripts for the J-Link.

Writes build/mibro_install.bat and build/mibro_go_back_to_original.bat.
"""

import re
import struct
from pathlib import Path

BUILD = Path(__file__).resolve().parents[1] / "build"
p = (BUILD / "flash_writer.bin").read_bytes()
p += b"\0" * (-len(p) % 4)
rows = [(0x20010000 + i, struct.unpack_from("<I", p, i)[0]) for i in range(0, len(p), 4)]
stub = struct.unpack("<5I", (BUILD / "hold_cpu.bin").read_bytes())
HEAD = r"""@echo off
setlocal EnableDelayedExpansion
title @TITLE@
if not defined JLINK set "JLINK=A:\Program Files\SEGGER\JLink_V1016\JLink.exe"
if not exist "%JLINK%" set "JLINK=%ProgramFiles%\SEGGER\JLink\JLink.exe"
set "OUT=C:\Users\Public\mibro\start"
set "RUNJ="%JLINK%" -device CORTEX-M4 -if SWD -speed 1000 -autoconnect 1"
if not exist "%JLINK%" (
  echo Could not find "%JLINK%"
  echo Install the J-Link software, or set JLINK to the full path of JLink.exe first.
  pause
  exit /b 1
)
if not exist "%OUT%" mkdir "%OUT%"
"""


def S(name, lines):
    return "".join(
        ("> " if k == 0 else ">>") + f'"%OUT%\\{name}.jlink" echo {l}\n' for k, l in enumerate(lines)
    )


def R(name):
    return f'%RUNJ% -CommandFile "%OUT%\\{name}.jlink" > "%OUT%\\{name}.txt" 2>&1\n'


HOLD = (
    ["halt"] * 4
    + [
        "regs",
        "mem32 0x400E0024 1",
        "mem32 0x40001010 1",
        "mem32 0x2003DF00 4",
        "mem32 0x2003FFD0 C",
        "mem32 0x400E00EC 1",
        "mem32 0x20037CB0 2",
    ]
    + [f"w4 0x{0x20037F00 + i * 4:08X} 0x{v:08X}" for i, v in enumerate(stub)]
    + ["SetPC 0x20037F00", "mem32 0x20037F00 1", "exit"]
)
LOAD = r"""echo Copying my writer program into RAM...
set "C=%OUT%\w_load.jlink"
> "%C%" echo halt
(for /f "tokens=2,3" %%A in ('findstr /b /c:"::W " "%~f0"') do @echo w4 0x%%A 0x%%B) >>"%C%"
(for /f "tokens=2,3" %%A in ('findstr /b /c:"::W " "%~f0"') do @echo mem32 0x%%A 1) >>"%C%"
>>"%C%" echo w4 0x2001F000 0x0
>>"%C%" echo w4 0x2001F004 0x0
>>"%C%" echo w4 0x2001F008 0x0
>>"%C%" echo exit
(for /f "tokens=2,3" %%A in ('findstr /b /c:"::W " "%~f0"') do @echo %%A = %%B) >"%OUT%\w_expected.txt"
%RUNJ% -CommandFile "%C%" > "%OUT%\w_load.txt" 2>&1
(for /f "tokens=1,3" %%A in ('findstr /b /c:"2001" "%OUT%\w_load.txt"') do @echo %%A = %%B) >"%OUT%\w_readback.txt"
fc "%OUT%\w_expected.txt" "%OUT%\w_readback.txt" >nul
if errorlevel 1 (
  echo It did not copy correctly, so I did not start it. The start chip was not changed.
  echo Switch the supply off and on, then run this again.
  goto end
)
"""
TAIL = r"""
:end
echo.
echo Logs are in %OUT%
pause
exit /b
rem ---- run one command of the writer program and wait for its answer ----
:do
> "%OUT%\w_go.jlink" echo halt
>>"%OUT%\w_go.jlink" echo w4 0x2001F000 0x%1
>>"%OUT%\w_go.jlink" echo w4 0x2001F008 0x0
>>"%OUT%\w_go.jlink" echo SetPC 0x20010000
>>"%OUT%\w_go.jlink" echo g
>>"%OUT%\w_go.jlink" echo exit
%RUNJ% -CommandFile "%OUT%\w_go.jlink" > "%OUT%\w_go_%2.txt" 2>&1
> "%OUT%\w_ask.jlink" echo halt
>>"%OUT%\w_ask.jlink" echo mem32 0x2001F000 4
>>"%OUT%\w_ask.jlink" echo mem32 0x2001F010 4
>>"%OUT%\w_ask.jlink" echo mem32 0x2001F020 4
>>"%OUT%\w_ask.jlink" echo regs
>>"%OUT%\w_ask.jlink" echo g
>>"%OUT%\w_ask.jlink" echo exit
set "N=0"
:ask
set /a N+=1
ping -n 4 127.0.0.1 >nul
%RUNJ% -CommandFile "%OUT%\w_ask.jlink" > "%OUT%\w_%2.txt" 2>&1
set "STEP="
set "RES="
for /f "tokens=4,5" %%A in ('findstr /b /c:"2001F000 = " "%OUT%\w_%2.txt"') do (
  set "STEP=%%A"
  set "RES=%%B"
)
if defined RES if not "%RES%"=="00000000" goto answered
echo   working, step %STEP:~-1%
if %N% LSS 60 goto ask
set "RES=000000FF"
:answered
for /f "tokens=3-6" %%A in ('findstr /b /c:"2001F010 = " "%OUT%\w_%2.txt"') do (
  set "CHIP=%%A"
  set "PROT=%%B"
  set "CA=%%C"
  set "CB=%%D"
)
for /f "tokens=3-5" %%A in ('findstr /b /c:"2001F020 = " "%OUT%\w_%2.txt"') do (
  set "TA=%%A"
  set "TB=%%B"
  set "ST=%%C"
)
echo   answer %RES:~-2%, chip %CHIP%, protection %PROT%, copies %CA:~-1% %CB:~-1%, tables %TA:~-1% %TB:~-1%, starts copy %ST:~-1%
exit /b
"""
INST = (
    HEAD.replace("@TITLE@", "Mibro Air - permanent install 4")
    + r"""echo PERMANENT INSTALL. After this the watch starts my system by itself after every power on.
echo.
echo This writes to the chip the watch starts from:
echo   1. practises on one empty 4 KB block: erase, write, erase
echo   2. replaces the OLD UNUSED firmware copy with the current firmware plus my starter
echo   3. writes the second start table, 4 KB, for that new copy
echo   4. only if all of it reads back right: marks the first start table as not in use, 2 bytes
echo If an older starter is installed, it first switches back to the original by rewriting the
echo first start table, 4 KB, as in your backup, and then does the steps above.
echo The original firmware copy that you use now is not erased or written.
echo To go back: run mibro_go_back_to_original.bat, or choose Original in the power menu, or hold the side button for 6 seconds while it starts.
echo.
echo Before you start: the watch must be running with its screen on, the original or my system,
echo a mibro_os file must have stored its copy with UPDATE, and flash_a.bin must be safe on the PC.
echo Do not switch the supply off until this says so.
echo.
set "ANSWER="
set /p "ANSWER=Type YES to load the program and only LOOK at the chip first: "
if /i not "%ANSWER%"=="YES" (
  echo Cancelled. Nothing was changed.
  goto end
)
if not exist "C:\Users\Public\mibro\backup_1\flash_a.bin" (
  echo I cannot find your backup C:\Users\Public\mibro\backup_1\flash_a.bin. Nothing was changed.
  goto end
)
for %%F in ("C:\Users\Public\mibro\backup_1\flash_a.bin") do if not "%%~zF"=="1048576" (
  echo Your backup flash_a.bin does not have the right size. Nothing was changed.
  goto end
)
"""
    + S("w_hold", HOLD)
    + r"""set "TRY=0"
:hold
set /a TRY+=1
echo Stopping the watch, try %TRY%
"""
    + R("w_hold")
    + f"""findstr /b /c:"20037F00 = {stub[0]:08X}" "%OUT%\\w_hold.txt" >nul && goto held
"""
    + r"""if %TRY% LSS 15 (
  ping -n 2 127.0.0.1 >nul
  goto hold
)
echo Could not reach the watch. Nothing was changed.
goto end
:held
copy /y "%OUT%\w_hold.txt" "%OUT%\starter_state_%RANDOM%.txt" >nul
for /f "tokens=3-6" %%A in ('findstr /b /c:"2003DF00 = " "%OUT%\w_hold.txt"') do echo Status of the installed starter: %%A %%B %%C %%D
"""
    + LOAD
    + r"""echo Looking at the start chip, read only...
call :do 4C4F4F4B look
if "%RES%"=="000000E1" (
  echo The screen was off. Nothing was changed. Switch the supply off and on and run this with the screen on.
  goto end
)
if not "%RES%"=="00000001" (
  echo The chip is not as I expected. Nothing was changed. The answer codes are in docs/HARDWARE.md.
  echo Switch the supply off and on to get the watch back.
  goto end
)
echo The original firmware is there, bit for bit.
if "%ST%"=="00000002" echo An installed starter was found. If it is an older version, this replaces it.
echo.
set "ANSWER="
set /p "ANSWER=Last question. Type INSTALL to write to the start chip: "
if /i not "%ANSWER%"=="INSTALL" (
  echo Cancelled. Nothing was changed. Switch the supply off and on.
  goto end
)
echo Writing. This takes up to 2 minutes. DO NOT switch the supply off.
call :do 494E5354 install
if not "%RES%"=="000000EB" goto result
echo The unused part is not as in your backup. That is normal only if an earlier install was interrupted.
set "ANSWER="
set /p "ANSWER=Was it interrupted before? Type AGAIN to continue it: "
if /i not "%ANSWER%"=="AGAIN" (
  echo Stopped. The original still starts. Switch the supply off and on. Report it as an issue with this text.
  goto end
)
call :do 41474149 install
:result
echo.
if "%RES%"=="00000001" goto good
if "%RES%"=="00000002" (
  echo ALREADY INSTALLED: exactly this version is in the watch, so nothing was written.
  goto end
)
echo NOT INSTALLED. It stopped itself with answer %RES:~-2%.
if "%ST%"=="00000001" echo The original firmware still starts, that was checked.
if not "%ST%"=="00000001" echo DO NOT switch the supply off yet. Save everything in this window and ask for help first.
goto end
:good
echo INSTALLED, and everything was read back and checked.
echo Now switch the supply off, wait 2 seconds, and on again. 
echo The original shows first, then my system starts a few seconds later.
"""
    + TAIL
)
BACK = (
    HEAD.replace("@TITLE@", "Mibro Air - back to the original")
    + r"""echo BACK TO THE ORIGINAL. After this the watch starts the original firmware again.
echo.
echo It rewrites the first start table, 4 KB, exactly as in your backup. Nothing else is written.
echo It first checks that the original firmware copy is there, bit for bit.
echo It works with the original or my system on the screen, and also if the watch does not start.
echo.
set "ANSWER="
set /p "ANSWER=Turn the watch screen on if you can, then type YES: "
if /i not "%ANSWER%"=="YES" (
  echo Cancelled. Nothing was changed.
  goto end
)
"""
    + S("w_hold", HOLD)
    + r"""set "TRY=0"
echo If the watch does not start: switch its supply off, wait 2 seconds, and on, again and again,
echo until this says STOPPED.
:hold
set /a TRY+=1
"""
    + R("w_hold")
    + f"""findstr /b /c:"20037F00 = {stub[0]:08X}" "%OUT%\\w_hold.txt" >nul && goto held
"""
    + r"""if %TRY% LSS 200 goto hold
echo Could not reach the watch. Nothing was changed.
goto end
:held
echo STOPPED on try %TRY%. Leave the supply on now.
"""
    + LOAD
    + r"""echo Checking the original and switching back...
call :do 554E444F undo
echo.
if "%RES%"=="00000001" goto good
if "%RES%"=="00000002" goto good
if "%RES%"=="000000E1" (
  echo The chip was asleep because the screen was off. Nothing was changed.
  echo Run this again with the screen on, or switch the supply off and on while it is trying.
  goto end
)
echo It stopped itself with answer %RES:~-2%. Nothing was changed if the answer starts with E1 or E7 to E9.
echo The watch is standing still now. Switch its supply off and on to use it again.
echo Save everything in this window: the answer codes are in docs/HARDWARE.md.
goto end
:good
echo DONE. The original firmware starts again. Switch the supply off, wait 2 seconds, and on.
"""
    + TAIL
)
for name, T in (("mibro_install.bat", INST), ("mibro_go_back_to_original.bat", BACK)):
    # every jump must have its label
    miss = {x for y in re.findall(r"goto (\w+)|call :(\w+)", T) for x in y if x} - set(
        re.findall(r"(?m)^:(\w+)", T)
    )
    assert not miss, miss
    for l in T.split("\n"):  # a bracket inside a block's text would end the block early
        if l.startswith("  echo") and ")" in l:
            print("bracket", l)
    T += "\n" + "".join(f"::W {a:08X} {v:08X}\n" for a, v in rows)
    (BUILD / name).write_text(T, encoding="ascii", newline="\r\n")
    print(name, len(rows))
