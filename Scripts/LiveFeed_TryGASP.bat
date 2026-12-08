@echo off
rem LIVE FEED - switch C:\Dev\LiveFeed to the "gasp" branch: the officer on the Game Animation Sample's full-body locomotion.
rem Close Unreal first. Takes a few minutes the first time (copies about 2 GB of sample content from C:\Dev\GASP).
rem Back to normal: LiveFeed_BackToMain.bat
setlocal
set "UE=C:\Users\jjack\Epic Games\UE_5.8"
set "PROJ=C:\Dev\LiveFeed"
tasklist /FI "IMAGENAME eq UnrealEditor.exe" | find /I "UnrealEditor.exe" >nul && (echo Unreal is open. Close it, then run this again. & pause & exit /b 1)
cd /d "%PROJ%" || goto fail
git diff --quiet && git diff --cached --quiet || (echo There are uncommitted changes here. Commit or stash them first: & git status --short & pause & exit /b 1)
git checkout gasp || goto fail
python Scripts\migrate_gasp.py in || goto fail
call "%UE%\Engine\Build\BatchFiles\Build.bat" LiveFeedEditor Win64 Development "-Project=%PROJ%\LiveFeed.uproject" -WaitMutex || goto fail
"%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%PROJ%\LiveFeed.uproject" -run=pythonscript -script="%PROJ%/Scripts/create_gasp_officer.py" -unattended -nosplash -nullrhi
if not exist "%PROJ%\Content\LiveFeed\GASP\BP_LFOfficer_GASP.uasset" goto fail
echo.
echo Done: on the gasp branch. Open LiveFeed.uproject and press Play; you are the officer on GASP locomotion.
echo (Add -NoGASP to the game's command line to play the old body on this branch.)
pause
exit /b 0
:fail
echo.
echo Something failed (see above). Nothing on main was changed. LiveFeed_BackToMain.bat returns you to main.
pause
exit /b 1
