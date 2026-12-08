@echo off
rem LIVE FEED - back from the "gasp" branch to main. Close Unreal first.
rem The sample content is moved out to C:\Dev\LiveFeed_GASPContent (kept, so LiveFeed_TryGASP.bat is quick next time).
setlocal
set "UE=C:\Users\jjack\Epic Games\UE_5.8"
set "PROJ=C:\Dev\LiveFeed"
tasklist /FI "IMAGENAME eq UnrealEditor.exe" | find /I "UnrealEditor.exe" >nul && (echo Unreal is open. Close it, then run this again. & pause & exit /b 1)
cd /d "%PROJ%" || goto fail
for /f %%b in ('git rev-parse --abbrev-ref HEAD') do set "BR=%%b"
if /I not "%BR%"=="gasp" (echo Already on %BR%, not the gasp branch. & pause & exit /b 0)
git diff --quiet && git diff --cached --quiet || (echo There are uncommitted changes on the gasp branch. Commit or stash them first: & git status --short & pause & exit /b 1)
python Scripts\migrate_gasp.py out || goto fail
git checkout main || goto fail
call "%UE%\Engine\Build\BatchFiles\Build.bat" LiveFeedEditor Win64 Development "-Project=%PROJ%\LiveFeed.uproject" -WaitMutex || goto fail
echo.
echo Done: back on main, as before. Open LiveFeed.uproject as usual.
pause
exit /b 0
:fail
echo.
echo Something failed (see above).
pause
exit /b 1
