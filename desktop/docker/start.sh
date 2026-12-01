#!/usr/bin/env bash
set -euo pipefail

pids=()
cleanup() {
    if (( ${#pids[@]} )); then
        kill "${pids[@]}" 2>/dev/null || true
        wait "${pids[@]}" 2>/dev/null || true
    fi
}
trap cleanup EXIT
trap 'exit 0' TERM INT

Xvfb "$DISPLAY" -screen 0 1280x900x24 -nolisten tcp &
pids+=("$!")
for (( attempt=0; attempt<50; attempt++ )); do
    xdpyinfo >/dev/null 2>&1 && break
    sleep 0.1
done
xdpyinfo >/dev/null

openbox --sm-disable &
pids+=("$!")
x11vnc -display "$DISPLAY" -listen 127.0.0.1 -rfbport 5900 -forever -shared -nopw &
pids+=("$!")
websockify --web /usr/share/novnc 6080 127.0.0.1:5900 &
pids+=("$!")
Minuta &
app_pid=$!
pids+=("$app_pid")

wait -n -p stopped "${pids[@]}" || exit $?
[[ "$stopped" == "$app_pid" ]]
