# How far setup is (sourced, bash): the step table the double-click installer's bar uses (tools/install_gui.sh) and the
# "progress <0..1> <text>" lines a launcher's setup step prints (setup.sh --prepare: RecompLauncher's prepare step, as
# tools/recomplauncher.ps1 does on Windows). tools/setup.sh's own lines say where it is:
#   "== [<step>/<steps>] <what>   (<n> min so far)"   a step begins
#   "[<part>]"                                         tools/rebuild_win.py: one of its parts begins (step 7)
#   "  progress: <n>% <detail>"                        a long step's own progress (download, build parts, training)

# How long each step takes, in seconds: a ROG Ally's own times (2026-12-30: 18 min in all, 8 cores, 4 compile jobs). Step 2
# is nearly all the compiler's 1.9 GB download and its unpacking (only the unpacking with the release's setup-files; none
# when it is there already), step 7 the build. They
# are the bar's weights and the first guess of the time left; each step's own progress then takes over.
# (Uses $here, the port's folder, and $step_now, the step setup is in.)
secs=()
step_now=0
step_secs() {   # step_secs <steps>
    local tools=360 build=600 cores
    [ -d "$here/setup-files/dl" ] && tools=90   # (the release's own files: only unpacking, no download)
    [ -f "$here/tools-cache/llvm/.ready" ] && [ $step_now -lt 2 ] && tools=20
    [ ${#secs[@]} -gt 0 ] && tools=${secs[1]}   # (kept: the compiler is ready while step 2 goes on)
    cores=$(nproc 2>/dev/null || echo 8); [ "$cores" -lt 16 ] && build=$((600 * 16 / cores)); [ $build -gt 3000 ] && build=3000
    if [ "$1" = 10 ]; then secs=(20 $tools 60 5 1 60 $build 420 $((build / 2)) 5); else secs=(20 $tools 60 5 1 60 $build 8); fi
}
sum() { local t=0 x; for x in "$@"; do t=$((t + x)); done; echo $t; }
# rebuild.py's parts inside step 7: where each starts and how much of the step it takes (percent; the translation of
# the game's code is about half of it, the compile the other half)
part_start() {
    case "$1" in inputs|port|firmware) echo 0 ;; ppu) echo 1 ;; spu) echo 46 ;; jobs) echo 47 ;; compile) echo 52 ;; *) echo -1 ;; esac
}
part_size() { case "$1" in firmware|spu) echo 1 ;; ppu) echo 45 ;; jobs) echo 5 ;; compile) echo 48 ;; *) echo 0 ;; esac; }

# rl_progress: tools/setup.sh's lines on stdin; each goes on to stdout as it is, and after it, when the fraction or the
# step changed (at most once a second inside a step), "progress 0.NNN Step <n> of <steps>: <what> (<detail>)".
# The numbers start at 0.020 and never go back: setup.sh --prepare's check stays on 0.01, and RecompLauncher takes a
# second, different number for "building" (its prepare rules), so its window opens only for a real build.
# (A build that compiles the engine too (step 6's engine, Linux) runs two compiles in rebuild.py's compile part, each
# from 0 to 100%: the number waits near the end during the second, the game module, while its text goes on.)
rl_progress() {
    local line steps=8 step=0 stext="" base=0 part="" detail="" sp=0 all p s0 sz f best=20 txt last="" at=-1 newstep=0
    secs=(); step_now=0; step_secs 8; all=$(sum "${secs[@]}")
    while IFS= read -r line; do
        printf '%s\n' "$line"
        case "$line" in
            "== ["*/*"] "*)
                step="${line#== [}"; steps="${step#*/}"; steps="${steps%%]*}"; step="${step%%/*}"
                case "$step$steps" in *[!0-9]*) step=0; continue ;; esac
                stext="${line#*] }"; stext="${stext%%   (*}"; stext="${stext%% (*}"; detail=""; part=""   # (the name only)
                step_now=$step; [ ${#secs[@]} = "$steps" ] || { step_secs "$steps"; all=$(sum "${secs[@]}"); }
                base=$(sum "${secs[@]:0:$((step - 1))}"); sp=0; newstep=1 ;;
            "["*"]")
                part="${line#[}"; part="${part%]}"
                if [ "$(part_start "$part")" -ge 0 ]; then
                    sp=$(part_start "$part")
                    [ "$steps" = 10 ] && [ "$step" = 9 ] && sp=0   # (step 9 of 10 is only the compile)
                fi ;;
            "  progress: "*)
                detail="${line#  progress: }"; p="${detail%%%*}"
                if [ "$p" -ge 0 ] 2>/dev/null; then
                    s0=0; sz=100
                    if [ -n "$part" ] && [ "$(part_start "$part")" -ge 0 ] && ! { [ "$steps" = 10 ] && [ "$step" = 9 ]; }; then
                        s0=$(part_start "$part"); sz=$(part_size "$part")
                    fi
                    sp=$((s0 + sz * p / 100)); detail="${detail#*% }"
                fi ;;
            *) continue ;;
        esac
        [ "$step" -ge 1 ] 2>/dev/null || continue
        [ "$all" -gt 0 ] || all=1
        f=$(( (base + ${secs[$((step - 1))]:-0} * sp / 100) * 1000 / all ))
        [ $f -gt 990 ] && f=990
        [ $f -gt $best ] && best=$f
        txt="Step $step of $steps: $stext${detail:+ ($detail)}"
        if [ $newstep = 1 ] || { [ "$best $txt" != "$last" ] && [ $SECONDS -ne $at ]; }; then
            printf 'progress 0.%03d %s\n' "$best" "$txt"
            last="$best $txt"; at=$SECONDS; newstep=0
        fi
    done
}
