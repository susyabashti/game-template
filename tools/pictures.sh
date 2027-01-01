#!/bin/bash
# Draws pictures of the game without opening a window. GitHub's Macs do this for every pull request.
#
#   tools/pictures.sh OUT         the usual ones: every screen, each map at each time of day, the sample view in every look of
#                                 content/looks, and the plaza with each graphics setting
#   tools/pictures.sh OUT LIST    your own. Each line of the file LIST is a name and options for --screenshot, such as
#                                     gallery --map lantern-yard --phase evening --from-point 5,1.7,9,-2,1.4,-6
#                                     inked --screen play --bare --look ink
#                                     round --game --keys 1:Return,7:+W,9:-W --seconds 12
#                                 A line with --seconds makes a film: 30 numbered pictures for each second, in a folder of that
#                                 name. With - for LIST it reads the lines from the standard input.
#
# Build the game first. platforms/macos/app/offscreen.h lists the options.
set -o pipefail
case "${1:---help}" in -h|--help) sed -n '2,14p' "$0" | cut -c3-; exit 0;; esac
out=$1 list=$2 root="$(cd "$(dirname "$0")/.." && pwd)"
app=$(ls -d "$root"/build/platforms/macos/*.app/Contents/MacOS/* 2>/dev/null | head -1)
[ -x "$app" ] || { echo "Build the game first: cmake -S . -B build -G Ninja && cmake --build build"; exit 1; }
failed=0
draw() {  # What it is, then options.
    local what=$1; shift
    "$app" "$@" < /dev/null || { echo "Not drawn: $what"; failed=1; }
}
mkdir -p "$out"

if [ -n "$list" ]; then
    while read -r name options || [ -n "$name" ]; do
        [ -n "$name" ] || continue
        # shellcheck disable=SC2086  # The options are separate words.
        case " $options " in
            *" --seconds "*) mkdir -p "$out/$name" && draw "$name" --screenshot "$out/$name/$name.jpg" $options;;
            *) draw "$name" --screenshot "$out/$name.png" $options;;
        esac
    done < <(cat -- "$list")
    exit $failed
fi

mkdir -p "$out/screens" "$out/maps" "$out/looks" "$out/settings"
draw "the screens" --screenshot "$out/screens" --screen all --size 1440x900
for file in "$root"/content/maps/*/map.json; do
    map=$(basename "$(dirname "$file")")
    for phase in morning day evening; do draw "$map" --screenshot "$out/maps/$map-$phase.png" --map "$map" --phase $phase; done
done
for file in "$root"/content/looks/*.json; do
    look=$(basename "$file" .json)
    for phase in day evening; do draw "$look" --screenshot "$out/looks/$look-$phase.png" --screen play --bare --look "$look" --phase $phase; done
done
draw "the graphics settings" --settings-check --screenshots "$out/settings"
exit $failed
