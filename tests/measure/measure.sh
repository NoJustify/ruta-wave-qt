#!/bin/bash
# Measures the table of the README: RutaWave against the web app in its own Chrome. Run it before each release.
#   tests/measure/measure.sh [rounds]
# Needs kwin_wayland, systemd, python3 and google-chrome-stable. Every case gets a clean profile, a virtual compositor
# and a cgroup of its own; the compositor's share (the "empty" case) is taken off. A round takes about two minutes.
set -u
here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../.."); rounds=${1:-2}
work=$(mktemp -d "${TMPDIR:-/tmp}/rutawave-measure.XXXXXX"); trap 'rm -rf "$work"' EXIT
wait=40 span=12 track=fJ9rUzIMcZQ
build=${BUILD_DIR:-$work/build}

# Optimised as a release, but with the hooks that drive the interface (they are compiled out by NDEBUG).
cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE=-O2 > "$work/cmake.log" 2>&1 &&
    cmake --build "$build" --target rutawave > "$work/build.log" 2>&1 || { tail -30 "$work"/*.log; exit 1; }

play="4|Player.playItem({kind:'track',videoId:'$track',title:'B'})"
: > "$work/open.sc"
echo "$play" > "$work/play.sc"
printf '%s\n' "$play" "16|Player.pause()" > "$work/pause.sc"
{ echo "$play"; t=8
  for page in "{page:'explore'}" "{page:'charts'}" "{page:'search',query:'queen'}" "{page:'search',query:'океан'}" \
              "{page:'home'}" "{page:'search',query:'rock'}" "{page:'explore'}" "{page:'search',query:'jazz'}"; do
      echo "$t|Nav.open($page)"; t=$((t + 3)); done; } > "$work/browse.sc"
for f in play browse pause; do echo "39|'state '+Player.title+' t='+Math.round(Player.position)+' paused='+Player.paused+' page='+Nav.current.page" >> "$work/$f.sc"; done

# case NAME COMMAND : prints "NAME megabytes percent"
run() {
    local name=$1 unit=rwmeasure-$1-$RANDOM; shift
    printf '#!/bin/bash\nexec %s\n' "$*" > "$work/$name.sh"; chmod +x "$work/$name.sh"
    systemd-run --user --scope -q --unit="$unit" -p MemoryAccounting=yes -p CPUAccounting=yes timeout $((wait + span + 5)) \
        dbus-run-session -- kwin_wayland --virtual --width 1400 --height 900 --no-lockscreen --socket "$unit" \
        --exit-with-session "$work/$name.sh" > "$work/$name.log" 2>&1 &
    sleep $wait
    local group; group=/sys/fs/cgroup$(systemctl --user show -p ControlGroup --value "$unit.scope")
    local before after memory
    before=$(awk '/usage_usec/{print $2}' "$group/cpu.stat"); sleep $span; after=$(awk '/usage_usec/{print $2}' "$group/cpu.stat")
    memory=$(awk '$1=="anon"||$1=="shmem"{t+=$2}END{print int(t/1048576)}' "$group/memory.stat")
    echo "$name $memory $(awk "BEGIN{printf \"%.1f\", ($after-$before)/$span/10000}")" >> "$work/results"
    wait
}
app() { # NAME SCRIPT PARK_SECONDS
    local p=$work/profile-$1; mkdir -p "$p"/{c,d,k}
    export XDG_CONFIG_HOME=$p/c XDG_DATA_HOME=$p/d XDG_CACHE_HOME=$p/k QTWEBENGINE_CHROMIUM_FLAGS=--mute-audio \
           QT_FORCE_STDERR_LOGGING=1 QT_NO_XDG_DESKTOP_PORTAL=1 RUTAWAVE_SCRIPT=$work/$2.sc RUTAWAVE_PARK=$3
    run "$1" "$build/rutawave"
}
chrome() { # NAME PORT URL MODE; a page that did not load would make Chrome look light, so its result is dropped
    (sleep 3; timeout 52 python3 "$here/drive.py" "$2" "$4" > "$work/$1.drive" 2>&1) &
    run "$1" "google-chrome-stable --ozone-platform=wayland --no-first-run --no-default-browser-check --password-store=basic --mute-audio" \
        "--autoplay-policy=no-user-gesture-required --window-size=1280,800 --user-data-dir=$work/profile-$1 --remote-debugging-port=$2 --app='$3'"
    tail -n1 "$work/$1.drive" | grep -q "^ok" || sed -i "/^$1 /s/^/dropped-/" "$work/results"
}

song="https://music.youtube.com/watch?v=$track&list=RDAMVM$track"
for round in $(seq "$rounds"); do
    (run "empty-$round" "sleep 65") & (app "app-open-$round" open 600) & (app "app-play-$round" play 600) &
    (app "app-browse-$round" browse 600) & (app "app-pause-$round" pause 5) & wait
    (chrome "web-open-$round" $((9500 + round)) https://music.youtube.com/ open) & (chrome "web-play-$round" $((9550 + round)) "$song" play) &
    (chrome "web-browse-$round" $((9400 + round)) "$song" browse) & (chrome "web-pause-$round" $((9450 + round)) "$song" pause) & wait
    echo "round $round:"; grep -h "script: 'state" "$work"/app-*-"$round".log | sed 's/.*-> /  app /'; tail -qn1 "$work"/web-*-"$round".drive | sed 's/^/  web /'
done
awk -v rounds="$rounds" '
    { name = $1; sub(/-[0-9]+$/, "", name); memory[name] = memory[name] " " $2; cpu[name] = cpu[name] " " $3; sum[name] += $2; csum[name] += $3; n[name]++ }
    END {
        base = sum["empty"] / n["empty"]; cbase = csum["empty"] / n["empty"]
        printf "compositor alone: %d MB, %.1f %% (already taken off below)\n", base, cbase
        split("app-open web-open app-play web-play app-browse web-browse app-pause web-pause", order, " ")
        for (i = 1; i <= 8; i++) { k = order[i]; if (n[k]) printf "%-11s %4d MB %5.1f %% CPU   (raw:%s MB;%s %%)\n", k, sum[k] / n[k] - base, csum[k] / n[k] - cbase, memory[k], cpu[k] }
    }' "$work/results"
