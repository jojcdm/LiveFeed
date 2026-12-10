# LIVE FEED - runs the scripted playtest (lf.Playtest) on one level and collects its frames, perf log and a video.
#   powershell -ExecutionPolicy Bypass -File Scripts\playtest.ps1 -Level range -Out Saved\Playtest\round_1
# -Level range | motel. -Extra ", show Translucency" appends console commands (for A/B tests). Frames go to <Out>\<level>\NNNN_step.png, the log lines to playtest_log.txt, and (if ffmpeg is
# -Args2 "-RangeSet=D" adds command-line switches. With ffmpeg (on PATH or from winget) also <Out>\<level>.mp4 at 4 frames/s. Rendered offscreen, so it can run with no display.
param([ValidateSet("range", "motel")][string]$Level = "range", [string]$Out = "Saved\Playtest\latest", [int]$TimeoutSec = 420, [string]$Extra = "", [string]$Args2 = "")
$root = Split-Path -Parent $PSScriptRoot
$exe = "C:\Users\jjack\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
$map = @{ range = "/Game/LiveFeed/Maps/Lvl_Range"; motel = "/Game/LiveFeed/Maps/Lvl_Motel_Slice" }[$Level]
$mode = @{ range = 1; motel = 2 }[$Level]
$shots = Join-Path $root "Saved\Screenshots"
$log = Join-Path $root "Saved\Logs\LiveFeed.log"
$dest = Join-Path (Join-Path $root $Out) $Level
New-Item -ItemType Directory -Force $dest | Out-Null
$start = Get-Date
$argLine = "`"$root\LiveFeed.uproject`" $map -game -windowed -ResX=1280 -ResY=720 -nosplash -unattended -NoSound -RenderOffscreen -UseFixedTimeStep -FPS=30 $Args2 -ExecCmds=`"t.MaxFPS 30, lf.Playtest $mode$Extra`""
$p = Start-Process $exe -ArgumentList $argLine -PassThru
$null = $p.WaitForExit($TimeoutSec * 1000)
if (-not $p.HasExited) { $p.Kill(); "killed after $TimeoutSec s" }
$lines = Select-String -Path $log -Pattern "CAPTURE " | ForEach-Object { $_.Line -replace '^.*CAPTURE ', '' }
$lines | Set-Content (Join-Path $dest "playtest_log.txt")
$names = $lines | Where-Object { $_ -match '^shot \d+ = (\S+)' } | ForEach-Object { $null = $_ -match '^shot \d+ = (\S+)'; $Matches[1] }
$files = Get-ChildItem $shots -Recurse -Filter *.png | Where-Object { $_.LastWriteTime -gt $start } | Sort-Object LastWriteTime
"$Level : shots logged $($names.Count), files $($files.Count)"
for ($i = 0; $i -lt [Math]::Min($names.Count, $files.Count); $i++) { Move-Item $files[$i].FullName (Join-Path $dest ($names[$i] + '.png')) -Force }
$ff = (Get-Command ffmpeg -ErrorAction SilentlyContinue).Source
if (-not $ff) { $ff = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages" -Recurse -Filter ffmpeg.exe -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty FullName }
if ($ff) {
  $list = Join-Path $dest "frames.txt"
  Get-ChildItem $dest -Filter *.png | Sort-Object Name | ForEach-Object { "file '$($_.FullName -replace '\\', '/')'`nduration 0.25" } | Set-Content $list
  & $ff -y -loglevel error -f concat -safe 0 -i $list -vf "fps=4,format=yuv420p" -c:v libx264 -crf 20 (Join-Path (Join-Path $root $Out) "$Level.mp4")
  "video: " + (Join-Path $Out "$Level.mp4")
}
$lines | Where-Object { $_ -match 'playtest perf' } | Select-Object -Last 3
