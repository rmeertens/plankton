#!/bin/sh
# Serves website/ to this computer only, and opens it in Chrome or Edge (Safari has no Web MIDI).
cd "$(dirname "$0")/website" || exit 1
PORT=8300
URL="http://localhost:$PORT/"
browse() { open -a "Google Chrome" "$1" 2>/dev/null || open -a "Microsoft Edge" "$1" 2>/dev/null ||
           echo "Chrome or Edge not found. Open $1 in one of them."; }
if ! xcode-select -p >/dev/null 2>&1 && [ "$(command -v python3)" = /usr/bin/python3 ]; then
  browse "$PWD/index.html"          # no Python: the installer works as a file too
  exit
fi
if curl -s -o /dev/null "$URL"; then
  curl -s "$URL" | cmp -s - index.html && { browse "$URL"; exit; }     # already running
  echo "Port $PORT is in use by another program. Close it, then try again."
  exit 1
fi
(sleep 1; browse "$URL") &
echo "Plankton is at $URL. Keep this window open while you use it; close it to stop."
exec python3 -m http.server "$PORT" --bind 127.0.0.1
