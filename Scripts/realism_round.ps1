# LIVE FEED - one capture round of the realism loop: both levels, stills + motion clips, audio and a real-time perf pass.
#   powershell -ExecutionPolicy Bypass -File Scripts\realism_round.ps1 -Round 0 [-Level range|motel|both] [-Skip perf,audio]
# Output: Saved\Playtest\Realism_R<N>\<level>\ : frames\<step>_<name>_<k>.png (same name = same moment every round),
# clips\<step>.mp4 (30 fps), sheet_N.jpg (all non-clip frames), log.txt, audio.wav, perf.txt.
param([string]$Round = "0", [ValidateSet("range", "motel", "both")][string]$Level = "both", [string]$Skip = "", [int]$TimeoutSec = 900,
  [string]$Route = "", [string]$Size = "1280x720")   # -Route x: plays Scripts\playtest_routes\x.txt (use -Level range or motel) into Realism_R<N>\x
$root = Split-Path -Parent $PSScriptRoot
$exe = "C:\Users\jjack\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
$ff = (Get-Command ffmpeg -ErrorAction SilentlyContinue).Source
$shots = Join-Path $root "Saved\Screenshots"
function Invoke-Game([string]$Map, [string]$LogName, [string]$Switches, [string]$Cmds) {
  $argLine = "`"$root\LiveFeed.uproject`" $Map -game -windowed -ResX=$w -ResY=$h -nosplash -unattended -RenderOffscreen -FixedSeed -log=$LogName $Switches -ExecCmds=`"$Cmds`""
  $p = Start-Process $exe -ArgumentList $argLine -PassThru
  if (-not $p.WaitForExit($TimeoutSec * 1000)) { $p.Kill(); Write-Output "killed after $TimeoutSec s" }
  return
}
$w, $h = $Size -split "x"
$levels = if ($Level -eq "both") { @("range", "motel") } else { @($Level) }
foreach ($lv in $levels) {
  $map = @{ range = "/Game/LiveFeed/Maps/Lvl_Range"; motel = "/Game/LiveFeed/Maps/Lvl_Motel_Slice" }[$lv]
  $mode = @{ range = 1; motel = 2 }[$lv]
  $extra = ", lf.PlaytestShotSize $Size"
  $sub = $lv
  if ($Route) { $extra += ", lf.PlaytestRoute $Route"; $sub = $Route }
  $dest = Join-Path $root "Saved\Playtest\Realism_R$Round\$sub"
  if (Test-Path $dest) { Move-Item $dest ($dest + "_old_" + (Get-Date -Format yyyyMMdd_HHmmss)) }
  $frames = Join-Path $dest "frames"; $clips = Join-Path $dest "clips"
  New-Item -ItemType Directory -Force $frames, $clips | Out-Null
  # 1. Stills and clips, fixed 30 fps, no sound.
  $start = Get-Date
  $log = Join-Path $root "Saved\Logs\rr_$lv.log"
  Invoke-Game $map "rr_$lv.log" "-NoSound -UseFixedTimeStep -FPS=30" "t.MaxFPS 30, r.SetRes ${Size}w$extra, lf.Playtest $mode"
  $lines = Select-String -Path $log -Pattern "CAPTURE |Error:|Ensure|Fatal" | ForEach-Object { $_.Line }
  $lines | Set-Content (Join-Path $dest "log.txt")
  $names = @($lines | ForEach-Object { if ($_ -match 'CAPTURE shot \d+ = (\S+)') { $Matches[1] } })
  $files = @(Get-ChildItem $shots -Recurse -Filter *.png | Where-Object { $_.LastWriteTime -gt $start } | Sort-Object Name)
  Write-Output "$lv : shots logged $($names.Count), files $($files.Count)"
  for ($i = 0; $i -lt [Math]::Min($names.Count, $files.Count); $i++) { Move-Item $files[$i].FullName (Join-Path $frames ($names[$i] + '.png')) -Force }
  foreach ($g in (Get-ChildItem $frames -Filter *.png | Group-Object { $_.BaseName -replace '_\d{3}$', '' } | Where-Object { $_.Count -gt 20 })) {
    & $ff -y -loglevel error -framerate 30 -i (Join-Path $frames "$($g.Name)_%03d.png") -c:v libx264 -crf 18 -pix_fmt yuv420p (Join-Path $clips "$($g.Name).mp4")
  }
  # 2. Audio, through the engine's non-realtime output: it never opens a sound device, so nothing can reach the speakers, and
  # FLFMixRecorder (Source/LiveFeed/Audio) refuses to record, and mutes the game, on any other output. An offscreen window counts
  # as unfocused, which mutes the game, hence the volume multiplier. LF_AUDIO_MODE=2 adds a test beep every 5 s.
  # That output renders one fixed time step of sound per game tick (1/30 s, whatever -FPS says), so the game must run at a
  # fixed 30 fps: at 60 the wav came out twice as long as the run.
  if ($Skip -notmatch "audio") {
    $wav = Join-Path $root "Saved\BouncedWavFiles\lf_playtest.wav"
    $startA = Get-Date
    $audioMode = if ($env:LF_AUDIO_MODE) { [int]$env:LF_AUDIO_MODE } else { 1 }
    Invoke-Game $map "rr_${lv}_audio.log" "-UseFixedTimeStep -FPS=30 -ini:Engine:[Audio]:AudioMixerModuleName=NonRealtimeAudioRenderer,[Audio]:UnfocusedVolumeMultiplier=1.0" "t.MaxFPS 30, lf.PlaytestShots 0, lf.PlaytestAudio $audioMode$extra, lf.Playtest $mode"
    if ((Test-Path $wav) -and (Get-Item $wav).LastWriteTime -gt $startA) { Move-Item $wav (Join-Path $dest "audio.wav") -Force } else { Write-Output "$lv : no audio file" }
    Select-String -Path (Join-Path $root "Saved\Logs\rr_${lv}_audio.log") -Pattern "CAPTURE (step|impact|audio|beep|sound)" | ForEach-Object { $_.Line } | Set-Content (Join-Path $dest "audio_log.txt")
  }
  # 3. Real time, uncapped, no screenshots: frame rate and hitches.
  if ($Skip -notmatch "perf") {
    Invoke-Game $map "rr_${lv}_perf.log" "-NoSound" "t.MaxFPS 0, r.VSync 0, lf.PlaytestShots 0$extra, lf.Playtest $mode"
    Select-String -Path (Join-Path $root "Saved\Logs\rr_${lv}_perf.log") -Pattern "playtest perf" | ForEach-Object { $_.Line -replace '^.*CAPTURE ', '' } | Set-Content (Join-Path $dest "perf.txt")
  }
}
