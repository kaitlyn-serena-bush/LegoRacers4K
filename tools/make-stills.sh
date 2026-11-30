#!/bin/bash
# Makes the race pickers' still pictures that ship with the game (stills/ in the game data, beside the HD folder), so the
# pickers never have to take them while someone plays. Runs the Linux build headless (Xvfb at 4K
# with a window manager so fullscreen works) over Circuit Race, Single Race and Time Trial, once with
# HD textures and once with the originals, and checks every picture was made.
#
# Usage: tools/make-stills.sh <LEGORacers binary> <game data dir> <HD dir> <out dir>
# Needs: Xvfb, openbox (or any window manager), a Vulkan or GL driver (lavapipe/llvmpipe is fine).
# Copy <out dir>/*.png into stills/ beside the HD folder (LegoRacersArt/stills, or "LEGO Racers 4K Data/stills"). Raise c_stillsVersion in
# miniwin/src/d3d/backends/stills.cpp (and run this again) when the previews' look changes.
set -u
BIN=$(realpath "$1"); DATA=$2; HD=$3; OUT=$(mkdir -p "$4" && realpath "$4")
DISP=:93
Xvfb $DISP -screen 0 3840x2160x24 >/dev/null 2>&1 &
XPID=$!
sleep 2
DISPLAY=$DISP openbox >/dev/null 2>&1 &
WPID=$!
sleep 2
# Main menu: Down to SINGLE PLAYER, Enter (Circuit Race); Right on the title cycles to Single Race,
# then Time Trial. Each screen gets 25 s, plenty for a software renderer.
KEYS="10000:81,10600:40,35000:79,60000:79"
status=0
for mode in hd orig; do
	rm -f "$OUT"/$mode-*.png
	extra=(--hd "$HD")
	[ $mode = orig ] && extra=(--nohd)
	(cd "$(dirname "$BIN")" && env DISPLAY=$DISP SDL_AUDIODRIVER=dummy RACERS_STILLS_DIR="$OUT" RACERS_STILLS_RETAKE=1 \
		RACERS_AUTOKEY="$KEYS" timeout -s KILL 90 "$BIN" --path "$DATA" "${extra[@]}" -novideo >"$OUT/$mode-log.txt" 2>&1)
	sleep 2 # let the last files finish writing
	for name in circuit race timetrial; do
		case $name in circuit) n=7 ;; *) n=13 ;; esac
		for ((i = 0; i < n; i++)); do
			[ -s "$OUT/$mode-$name$i-v"*.png ] || { echo "missing $mode $name$i"; status=1; }
		done
	done
	echo "$mode: $(ls "$OUT"/$mode-*.png | wc -l) pictures"
done
kill $WPID $XPID 2>/dev/null
exit $status
