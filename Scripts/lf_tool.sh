#!/bin/bash
# LIVE FEED - one Unreal process at a time, for several agents working in this folder at once (realism loop, 2026-12-11).
#   Scripts/lf_tool.sh build                          compile LiveFeedEditor, prints errors only
#   Scripts/lf_tool.sh py Scripts/x.py [VAR=value]    run an editor Python script headless, prints its errors/LIVE FEED lines
#   Scripts/lf_tool.sh capture <name> <range|motel> [Skip]   capture round to Saved/Playtest/Realism_R<name>/<level>
# Waits for the lock (a folder; a lock whose owner process is gone is taken over).
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; cd "$ROOT" || exit 1
LOCK="$ROOT/Saved/lf_tool.lock"
UE="/c/Users/jjack/Epic Games/UE_5.8/Engine"
mkdir -p "$ROOT/Saved"
waited=0
until mkdir "$LOCK" 2>/dev/null; do
  owner=$(cat "$LOCK/pid" 2>/dev/null)
  if [ -n "$owner" ] && ! kill -0 "$owner" 2>/dev/null; then rm -f "$LOCK/pid" "$LOCK/what"; rmdir "$LOCK" 2>/dev/null; continue; fi
  [ $((waited % 60)) -eq 0 ] && echo "waiting for: $(cat "$LOCK/what" 2>/dev/null)"
  sleep 3; waited=$((waited + 3))
done
echo $$ > "$LOCK/pid"; echo "$*" > "$LOCK/what"
trap 'rm -f "$LOCK/pid" "$LOCK/what"; rmdir "$LOCK" 2>/dev/null' EXIT
cmd="$1"; shift
case "$cmd" in
  build)
    "$UE/Build/BatchFiles/Build.bat" LiveFeedEditor Win64 Development "-Project=C:\\Dev\\LiveFeed\\LiveFeed.uproject" -WaitMutex 2>&1 | grep -E "error|Error|warning C|Result:|unresolved" | head -60 ;;
  py)
    s="$1"; shift; for v in "$@"; do export "$v"; done
    "$UE/Binaries/Win64/UnrealEditor-Cmd.exe" "C:\\Dev\\LiveFeed\\LiveFeed.uproject" -run=pythonscript "-script=C:/Dev/LiveFeed/$s" -unattended -nosplash -nullrhi -NoSound -log=lf_py.log > "$ROOT/Saved/lf_py_out.txt" 2>&1
    echo "exit $?"; grep -E "LogPython: Error|LogPython: Warning|LIVE FEED|Fatal|LogMaterial: Error|Failed to compile|error X" <(tail -n +1 "$ROOT/Saved/Logs/lf_py.log") | sed 's/^\[[^]]*\]\[[^]]*\]//' | tail -40 ;;
  capture)
    powershell -ExecutionPolicy Bypass -File Scripts/realism_round.ps1 -Round "$1" -Level "$2" -Skip "${3:-perf,audio}" ;;
  route)   # <name> <range|motel> <route> [Skip] [size]
    powershell -ExecutionPolicy Bypass -File Scripts/realism_round.ps1 -Round "$1" -Level "$2" -Route "$3" -Skip "${4:-perf,audio}" -Size "${5:-1920x1080}" ;;
  *) echo "unknown: $cmd"; exit 2 ;;
esac
