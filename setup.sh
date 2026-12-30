#!/usr/bin/env bash
# inFAMOUS: Festival of Blood native port -- Linux: one script for everything (launchers such as Quiver run this).
#   ./setup.sh                    first time: find your game, build it (15-60 min), then play;
#                                 after that: just play
#   ./setup.sh --setup            build (or rebuild after an update) without playing
#   ./setup.sh --play [...]       play only (tools/play.sh and its options)
#   ./setup.sh --disc <your game> [tools/setup.sh options]   say where your game is (--game is the same): the PSN
#                                 version's NPUA80657 (USA) or NPEA00322 (Europe) folder (the one holding PARAM.SFO and
#                                 USRDIR) or its .pkg. It also needs your license: --rap <file>.rap (or the .rap next to the game)
#   ./setup.sh --find-disc        print the game setup would use (an earlier setup's, or the one installed in RPCS3:
#                                 dev_hdd0/game/NPUA80657 or NPEA00322)
#   ./setup.sh --check-game <path>   print the game a picked folder or file is (as --disc takes it); exit 1 if none
#   ./setup.sh --prepare --game <your game> [--dry-run]   for launchers (recomplauncher.json, as Setup.exe --prepare):
#                                 build only, no message boxes, no desktop entry, Setup.exe's exit codes
#                                 (71 no game there, 85 no license found, 79 the build failed: play/setup.log)
# PORT_SETUP_NO_BOX=1: no message boxes (the caller shows its own: tools/install_gui.sh, the double-click installer).
# The game is built from YOUR copy, here, once: nothing of the game is in this download. RPCS3 is not needed: the
# PS3 firmware files come from Sony's own servers (or from RPCS3, when it has them).
set -u -o pipefail
here="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
cd "$here" || exit 1
exe="$here/work/port/build/FestivalOfBlood"
stamp="$here/work/setup-built-from"
withf="$here/work/launcher-built-with.txt"   # --prepare: what the build was made from (recomplauncher.json prepare.done)
current="$(cat "$here/port-version.txt" 2>/dev/null | tail -n 1)"

prepare=0; dry=0   # --prepare: a launcher's setup step (see the top)

say() { printf '%s\n' "$*"; }
gui_msg() {   # a message box when there is no terminal (a launcher started us), else the terminal
    if [ -t 1 ] || [ $prepare = 1 ] || [ -n "${PORT_SETUP_NO_BOX:-}" ]; then say "$1"; return; fi   # --prepare: the launcher shows the exit code's message
    # (zenity's text is Pango markup: a "&" or "<" in a folder name would hide the whole message)
    local m; m="$(printf '%s' "$1" | sed -e 's/&/\&amp;/g' -e 's/</\&lt;/g' -e 's/>/\&gt;/g')"
    if command -v zenity >/dev/null 2>&1; then zenity --info --title="inFAMOUS: Festival of Blood" --width=520 --text="$m" 2>/dev/null
    elif command -v kdialog >/dev/null 2>&1; then kdialog --title "inFAMOUS: Festival of Blood" --msgbox "$1" 2>/dev/null
    else say "$1"; fi
}

# The game: the PSN version, USA (NPUA80657) or Europe (NPEA00322): the same program, which picks its languages by the
# title ID in PARAM.SFO. The game folder: the one RPCS3 has installed (AppImage/EmuDeck, then Flatpak: dev_hdd0/game/<ID>)
IDS="NPUA80657 NPEA00322"
psn_folder() {   # psn_folder <folder>: the game's title folder (PARAM.SFO of NPUA80657 or NPEA00322 + its EBOOT)
    [ -f "$1/PARAM.SFO" ] && [ -f "$1/USRDIR/EBOOT.BIN" ] && grep -qaE "NPUA80657|NPEA00322" "$1/PARAM.SFO" 2>/dev/null
}
# this folder's own copy, from an earlier setup (tools/game_source.py put it there)
# (the one game/disc holds first: an install that went from one version to the other keeps the old folder too)
own_game() {
    local id
    for id in $IDS; do
        grep -qa "$id" "$here/game/disc/PS3_GAME/PARAM.SFO" 2>/dev/null && psn_folder "$here/game/dev_hdd0/game/$id" \
            && { printf '%s\n' "$here/game/dev_hdd0/game/$id"; return 0; }
    done
    for id in $IDS; do psn_folder "$here/game/dev_hdd0/game/$id" && { printf '%s\n' "$here/game/dev_hdd0/game/$id"; return 0; }; done
    return 1
}
find_disc() {
    local h id
    for h in "${XDG_CONFIG_HOME:-$HOME/.config}/rpcs3/dev_hdd0" "$HOME/.var/app/net.rpcs3.RPCS3/config/rpcs3/dev_hdd0"; do
        for id in $IDS; do psn_folder "$h/game/$id" && { printf '%s\n' "$h/game/$id"; return 0; }; done
    done
    return 1
}
# game_pick <path>: the game a picked folder or file is, as tools/setup.sh --disc takes it (it checks which game it is):
# the title folder NPUA80657 or NPEA00322 (picked itself, its USRDIR, or a folder above it such as RPCS3's own), a .pkg file, the one
# game folder inside the picked one, else the one .pkg in it (a folder picker can't pick a file). Nothing and 1 when
# there is none.
game_pick() {
    local d="$1" c n=0 one="" f
    [ "$d" = "/" ] || d="${d%/}"
    [ -n "$d" ] || return 1
    if [ -f "$d" ]; then
        [ "$(head -c 4 "$d" 2>/dev/null | od -An -tx1 | tr -d ' \n')" = 7f504b47 ] && { printf '%s\n' "$d"; return 0; }   # \x7fPKG
        return 1
    fi
    for c in "$d" "$d/PS3_GAME" "$d/NPUA80657" "$d/game/NPUA80657" "$d/dev_hdd0/game/NPUA80657" \
             "$d/NPEA00322" "$d/game/NPEA00322" "$d/dev_hdd0/game/NPEA00322"; do
        psn_folder "$c" && { printf '%s\n' "$c"; return 0; }
    done
    [ "$(basename "$d")" = USRDIR ] && psn_folder "$(dirname "$d")" && { dirname "$d"; return 0; }
    for c in "$d"/*/; do c="${c%/}"; psn_folder "$c" && { n=$((n + 1)); one="$c"; }; done
    [ $n = 1 ] && { printf '%s\n' "$one"; return 0; }
    [ $n = 0 ] || return 1
    for f in "$d"/*.pkg "$d"/*.PKG; do [ -f "$f" ] && { n=$((n + 1)); one="$f"; }; done
    [ $n = 1 ] && { printf '%s\n' "$one"; return 0; }
    return 1
}
# Prints the chosen folder, and nothing else, on stdout: the caller reads it with $(ask_disc). The question and
# every message go to stderr (GitHub #54: the question was printed on stdout, so it became the "folder").
ask_disc() {
    local d=""
    local text="Choose your inFAMOUS: Festival of Blood (PSN version): its NPUA80657 (USA) or NPEA00322 (Europe) folder (the one that holds PARAM.SFO and USRDIR), or the folder with its .pkg."
    if [ -t 0 ]; then
        say "$text" >&2; read -r -p "Game folder (or .pkg file): " d
        # typed or dragged into the terminal: quotes around it, a trailing space, ~ for the home folder
        d="${d#"${d%%[![:space:]]*}"}"; d="${d%"${d##*[![:space:]]}"}"
        case "$d" in \'*\') d="${d#\'}"; d="${d%\'}" ;; \"*\") d="${d#\"}"; d="${d%\"}" ;; esac
        case "$d" in "~") d="$HOME" ;; "~/"*) d="$HOME/${d#"~/"}" ;; esac
    elif command -v zenity >/dev/null 2>&1; then
        d="$(zenity --file-selection --directory --title="$text" 2>/dev/null | tail -n 1)"
    elif command -v kdialog >/dev/null 2>&1; then
        d="$(kdialog --getexistingdirectory "$HOME" --title "$text" 2>/dev/null | tail -n 1)"
    fi
    [ "$d" = "/" ] || d="${d%/}"
    [ -z "$d" ] && return 1
    game_pick "$d" && return 0
    say "The game is not in: $d (no NPUA80657 or NPEA00322 folder with PARAM.SFO and USRDIR/EBOOT.BIN, no .pkg)" >&2
    return 1
}

build() {
    local args=("$@") have_disc=0 a
    for a in "${args[@]}"; do case "$a" in --disc|--game|--disc=*|--game=*) have_disc=1 ;; esac; done
    if [ $have_disc = 0 ]; then
        local disc=""
        disc="$(own_game)"   # the copy an earlier setup put here is used again
        [ -z "$disc" ] && disc="$(find_disc)"
        [ -z "$disc" ] && disc="$(ask_disc)"
        if [ -z "$disc" ]; then
            gui_msg "Setup needs your inFAMOUS: Festival of Blood: the PSN version's NPUA80657 (USA) or NPEA00322 (Europe) folder, or its .pkg. Run: ./setup.sh --disc <your game>"
            exit 2
        fi
        say "Your game: $disc"
        args=(--disc "$disc" "${args[@]}")
    fi
    mkdir -p "$here/work/logs" "$here/play"
    local failcode=1; [ $prepare = 1 ] && { failcode=79; args+=(--no-desktop); }
    rm -f "$stamp" "$withf"   # a build cut short never looks finished (--prepare's "Already built")
    say "Building Festival of Blood from your copy (once; 15-60 minutes). The log: work/logs/setup.log"
    # the PC stays awake while it builds (as Setup.exe on Windows): systemd-inhibit, where this session may use it
    local awake=()
    if command -v systemd-inhibit >/dev/null 2>&1 && timeout 10 systemd-inhibit --what=idle:sleep --who="Festival of Blood setup" \
            --why="building the game" true >/dev/null 2>&1; then
        awake=(systemd-inhibit --what=idle:sleep --who="Festival of Blood setup" --why="building the game")
    fi
    local ok=1
    if [ $prepare = 1 ]; then
        # a launcher's setup step: setup's lines, and after them "progress <0..1> <text>" (tools/setup_progress.sh)
        . "$here/tools/setup_progress.sh"
        ${awake[@]+"${awake[@]}"} bash "$here/tools/setup.sh" "${args[@]}" 2>&1 | tee "$here/work/logs/setup.log" | rl_progress || ok=0
    else
        ${awake[@]+"${awake[@]}"} bash "$here/tools/setup.sh" "${args[@]}" 2>&1 | tee "$here/work/logs/setup.log" || ok=0
    fi
    if [ $ok = 0 ]; then
        cp -f "$here/work/logs/setup.log" "$here/play/setup.log" 2>/dev/null   # a launcher's Logs button opens play/
        if [ $prepare = 1 ]; then
            # the reason last, in words the player can act on: a launcher shows the last lines
            local why; why="$(sed -n 's/^== FAILED: //p' "$here/work/logs/setup.log" | tail -n 1)"
            [ -n "$why" ] || why="the build stopped (the whole log: play/setup.log)"
            if grep -q '^  needs: rap' "$here/work/logs/setup.log"; then   # the license is missing
                failcode=85
                say "wrong-input rap $why. Choose your .rap license file in the license row, then set up again."
            fi
            say "Setup stopped: $why"
            exit $failcode
        fi
        gui_msg "Setup stopped. The reason is at the end of $here/work/logs/setup.log"
        exit $failcode
    fi
    cp -f "$here/work/logs/setup.log" "$here/play/setup.log" 2>/dev/null
    [ -x "$exe" ] || { gui_msg "Setup finished without the game program. See $here/work/logs/setup.log"; exit $failcode; }
    printf '%s\n' "$current" > "$stamp"
    [ -n "${built_with:-}" ] && printf '%s\n' "$built_with" > "$withf"
}

# Launchers start us the way they start Setup.exe on Windows (GitHub #44: "unknown option --prepare"):
# --prepare anywhere on the line, --game for --disc (also --game=<path>, one argument: RecompLauncher's form for a copy
# it may leave out), --dry-run. --rap= (your license) is handed to tools/setup.sh too, and --firmware= (Sony's system
# software, PS3UPDAT.PUP, already downloaded) to tools/sony_files.py.
# No game given: the one this folder keeps. Built already from this version, this copy and these options:
# "progress 1 Already built" (a launcher runs this step again after every update and when an option changes).
for a in "$@"; do [ "$a" = "--prepare" ] && prepare=1; done
if [ $prepare = 1 ]; then
    rest=(); pup=""
    while [ $# -gt 0 ]; do
        case "$1" in
            --prepare|--pgo|--no-pgo|--rap=|--firmware=|--game=|--disc=) ;;   # (an input the launcher left empty)
            --dry-run) dry=1 ;;
            --game) rest+=(--disc) ;;
            --game=*|--disc=*) rest+=(--disc "${1#*=}") ;;
            --rap=*) rest+=(--rap "${1#*=}") ;;
            --firmware=*) pup="${1#*=}" ;;
            --firmware) pup="${2:-}"; [ $# -gt 1 ] && shift ;;
            *) rest+=("$1") ;;
        esac
        shift
    done
    set -- ${rest[@]+"${rest[@]}"}
    [ -n "$pup" ] && export PORT_PS3_FIRMWARE="$pup"   # tools/sony_files.py checks it, else downloads Sony's
    # A check stays on one number until "progress 1 Already built"; the build's numbers start above it (RecompLauncher
    # opens its window once a step prints two different ones). pip keeps no cache in ~/.cache: nothing outside this folder.
    say "progress 0.01 Checking your copy"
    export PIP_NO_CACHE_DIR=1
    disc=""; prev=""; own=0
    for a in "$@"; do [ "$prev" = "--disc" ] && disc="${a%/}"; prev="$a"; done
    if [ -z "$disc" ]; then disc="$(own_game)" && { own=1; set -- --disc "$disc" "$@"; }; fi
    if [ -n "$disc" ] && [ $own = 0 ] && g="$(game_pick "$disc")"; then
        # (the picked folder made into the game, as tools/setup.sh --disc takes it)
        rest=(); prev=""; for a in "$@"; do if [ "$prev" = "--disc" ]; then rest+=("$g"); else rest+=("$a"); fi; prev="$a"; done
        set -- "${rest[@]}"; disc="$g"
    fi
    if [ -z "$disc" ] || ! game_pick "$disc" >/dev/null; then
        why="No game in: ${disc:-(none given)}. Pick the NPUA80657 (USA) or NPEA00322 (Europe) folder (the one that holds PARAM.SFO and USRDIR), or the game's .pkg."
        say "wrong-input game $why"   # RecompLauncher's Easy Setup goes back to the game's row
        say "$why"
        exit 71
    fi
    if [ $dry = 1 ]; then say "Dry run: the game is $disc. Nothing was built."; exit 0; fi
    src="$(readlink -f "$disc")"; [ $own = 1 ] && src=""
    built_with="source=$src"
    if [ -x "$exe" ] && [ "$(cat "$stamp" 2>/dev/null)" = "$current" ] && [ -f "$withf" ]; then
        had="$(cat "$withf")"
        if [ -z "$src" ] || [ "$had" = "$built_with" ]; then
            say "progress 1 Already built"
            exit 0
        fi
    fi
    build "$@"
    say "Done."
    exit 0
fi

# RecompLauncher's Play (recomplauncher.json "start": setup.sh --play; it sets RECOMPLAUNCHER=1), as
# tools/recomplauncher.ps1 --play on Windows: the game writes only in this folder and RecompLauncher's data folder (its
# shader cache under <data>/cache, which its backups leave out; elsewhere the engine keeps it in ~/.cache/ps3recomp),
# fullscreen in its Big Picture mode, and play/launcher.log: what tools/play.sh said and the end of the session's own
# log, for the crash report RecompLauncher sends. Ends with the game's exit code. When RecompLauncher stops this script,
# the game stops too.
rl_play() {
    local log="$here/play/launcher.log" args=("$@") pid rc session
    mkdir -p "$here/play"
    if [ -z "${PS3RECOMP_VK_SHADER_CACHE:-}" ]; then
        export PS3RECOMP_VK_SHADER_CACHE="${RECOMPLAUNCHER_DATA:-$here/recompdata}/cache/shader_cache"
    fi
    if [ "${RECOMPLAUNCHER_MODE:-}" = bigpicture ]; then
        case " ${args[*]-} " in *" --fullscreen "*) ;; *) args+=(--fullscreen) ;; esac
    fi
    printf 'setup.sh --play %s, %s, launcher %s (%s)\n' "$(date '+%Y-%m-%d %H:%M')" "$(uname -sr)" \
        "${RECOMPLAUNCHER_VERSION:--}" "${RECOMPLAUNCHER_MODE:--}" > "$log"
    printf '> tools/play.sh%s\n' "$(printf ' %q' ${args[@]+"${args[@]}"})" >> "$log"
    bash "$here/tools/play.sh" ${args[@]+"${args[@]}"} > >(tee -a "$log") 2>&1 &
    pid=$!
    trap 'kill -TERM "$pid" 2>/dev/null' TERM INT HUP
    wait "$pid"; rc=$?
    while kill -0 "$pid" 2>/dev/null; do wait "$pid"; rc=$?; done   # (a stop signal cut the wait short: wait again)
    trap - TERM INT HUP
    sleep 0.2   # (tee's last lines)
    echo "[tools/play.sh exit code $rc]" >> "$log"
    session="$(sed -n 's/.*Session folder: //p' "$log" | tail -n 1)"
    if [ -n "$session" ] && [ -f "$session/stderr.log" ]; then
        { echo "---- the end of $session/stderr.log"; tail -n 150 "$session/stderr.log"; } >> "$log"
    fi
    exit "$rc"
}

mode="auto"
case "${1:-}" in
    --setup) mode="setup"; shift ;;
    --play) mode="play"; shift ;;
    --find-disc)
        own_game || find_disc; exit ;;
    --check-game) game_pick "${2:-}"; exit ;;
    -h|--help) sed -n '2,/^set -u/p' "$0" | grep '^#'; exit 0 ;;
    "") ;;
    *) mode="setup-then-play" ;;   # tools/setup.sh options, e.g. --disc <folder>
esac

case "$mode" in
    play)
        [ -x "$exe" ] || { say "The game isn't built yet: run ./setup.sh first."; exit 80; }   # Setup.exe --play's code
        [ "${RECOMPLAUNCHER:-}" = 1 ] && rl_play "$@"
        exec bash "$here/tools/play.sh" "$@" ;;
    setup) build "$@"; say "Done. Play with ./setup.sh (or ./setup.sh --play)."; exit 0 ;;
    setup-then-play) build "$@"; exec bash "$here/tools/play.sh" ;;
    auto)
        # built, and from this version of the port: play; else build first (a new download, or an update)
        if [ -x "$exe" ] && [ "$(cat "$stamp" 2>/dev/null)" = "$current" ]; then exec bash "$here/tools/play.sh"; fi
        build; exec bash "$here/tools/play.sh" ;;
esac
