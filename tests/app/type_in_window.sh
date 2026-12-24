#!/bin/sh
# Types ls and scan in the real window of the game on Linux, stops the scan, makes the
# window smaller, and saves pictures of it. Then runs --measure. Its times are not a
# result, because the runner has no graphics card.
#
#   sh tests/app/type_in_window.sh PROGRAM FOLDER
#
# Needs a display that nobody uses, for example with
# xvfb-run -s "-screen 0 1600x900x24", and the programs xdotool and ImageMagick.
#
# Exit status: 0 when the typed text, the answer, Ctrl+C and the new size change the
# picture, and the program ends without an error, also after --measure. 1 when not.
set -eu

if [ $# -ne 2 ]; then
    echo "usage: $0 PROGRAM FOLDER" >&2
    exit 2
fi
program=$1
folder=$2

fail() {
    echo "type_in_window: $1" >&2
    exit 1
}

"$program" --screenshot "$folder/screenshot.png" || fail "--screenshot does not work"

"$program" &
game=$!
trap 'kill "$game" 2>/dev/null || true' EXIT
window=$(timeout 30 xdotool search --sync --onlyvisible --name '^No Route Home$') ||
    fail "no window"
# No window manager runs here, so nobody else gives the window the keyboard.
xdotool windowfocus --sync "$window"

picture() {
    import -window root "$folder/$1.png"
}

# Gives true when two pictures are the same. It does not look at the top bar, because
# the clock there changes each minute.
same() {
    area='[1600x836+0+64]'
    compare -metric AE "$folder/$1.png$area" "$folder/$2.png$area" null: 2>/dev/null
}

# Takes the picture NAME again and again until it is not the picture OLD, and does
# not change any more. The runner draws slowly, so a fixed time is not safe.
wait_for_change() {
    name=$1
    old=$2
    for _ in $(seq 40); do
        sleep 0.25
        picture "$name"
        if ! same "$name" "$old"; then
            sleep 0.5
            picture "$name"
            return
        fi
    done
    fail "the pictures $old and $name are the same"
}

convert -size 1600x900 xc:black "$folder/black.png"
wait_for_change window-start black
xdotool type 'l'
wait_for_change window-l window-start
xdotool type 'x'
wait_for_change window-lx window-l
xdotool key BackSpace
wait_for_change window-back window-lx
same window-back window-l || fail "Backspace does not delete the character"
xdotool type 's'
wait_for_change window-ls window-back
xdotool key Return
wait_for_change window-answer window-ls

# The progress of a scan changes all the time, until Ctrl+C stops it.
progress_moves() {
    picture window-first
    sleep 1
    picture window-later
    ! same window-first window-later
}

xdotool type 'scan 192.0.2.10'
xdotool key Return
wait_for_change window-scan window-answer
# AltGr is Ctrl and Alt on some systems, and it types letters.
xdotool key ctrl+alt+c
progress_moves || fail "Ctrl+Alt+C stops the scan"
xdotool key ctrl+c
stopped=no
for _ in 1 2; do
    if ! progress_moves; then
        stopped=yes
        break
    fi
done
picture window-stopped
[ "$stopped" = yes ] || fail "Ctrl+C does not stop the scan"
rm "$folder/window-first.png" "$folder/window-later.png"

xdotool windowsize --sync "$window" 1280 720
wait_for_change window-small window-stopped

# In the small window, the same picture is smaller. A window that the game does not
# draw again has only a part of the old picture, and that is 0.15 away.
convert "$folder/window-stopped.png" -resize 1280x720 "$folder/expected.png"
convert "$folder/window-small.png" -crop 1280x720+0+0 +repage "$folder/small.png"
difference=$(compare -metric RMSE "$folder/expected.png" "$folder/small.png" null: 2>&1 |
    sed 's/.*(\(.*\)).*/\1/')
awk "BEGIN { exit !($difference < 0.06) }" ||
    fail "the small window does not show the full screen of the game: $difference"
rm "$folder/expected.png" "$folder/small.png"
rm "$folder/black.png"

# SDL changes this signal into the event that closes the window.
kill -TERM "$game"
trap - EXIT
wait "$game" || fail "the game ended with an error"

"$program" --measure "$folder/times.csv" || fail "--measure does not work"
grep '^all,1800,' "$folder/times.csv" || fail "--measure does not write all frames"
echo "type_in_window: the window shows the typed text and the answer, and can change its size"
