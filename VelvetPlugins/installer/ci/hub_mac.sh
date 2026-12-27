#!/bin/bash
# Starts the freshly built Velvet Hub on the Mac runner and prints pictures of its window into the log.
APP="build/VelvetHub/VelvetHub_artefacts/Release/Velvet Hub.app"
shot() { screencapture -x -t png /tmp/s.png && sips -s format jpeg -s formatOptions 80 --resampleHeightWidthMax 1920 /tmp/s.png --out /tmp/s.jpg >/dev/null && { echo "SHOT-BEGIN $1"; base64 -i /tmp/s.jpg -b 100; echo "SHOT-END $1"; }; }
key() { osascript -e "tell application \"System Events\" to $1" 2>&1 | head -2; }
open "$APP"; sleep 8
PID=$(pgrep -f "MacOS/Velvet Hub" | head -1); [ -n "$PID" ] || { echo "FAIL  did not start"; exit 1; }
echo "PASS  starts"; key 'tell process "Velvet Hub" to get {position, size} of window 1'
shot library
A=$(ps -o cputime= -p "$PID"); sleep 6; echo "cpu time $A -> $(ps -o cputime= -p "$PID") over 6 s, rss $(ps -o rss= -p "$PID") KB"
key 'keystroke "f" using command down'; sleep 1; key 'keystroke "slowmo"'; sleep 1; shot search
key 'key code 36'; sleep 2; shot product
key 'keystroke "2" using command down'; sleep 2; shot installed
key 'key code 53'; sleep 1; key 'keystroke "3" using command down'; sleep 2; shot updates
key 'keystroke "q" using command down'; sleep 3
if kill -0 "$PID" 2>/dev/null; then echo "still running after cmd Q"; kill "$PID"; else echo "PASS  quits"; fi
ls ~/Library/Logs/DiagnosticReports 2>/dev/null | grep -i velvet && { echo "FAIL  crash report"; exit 1; }
exit 0
