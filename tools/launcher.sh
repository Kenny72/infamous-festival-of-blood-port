#!/usr/bin/env bash
# The game launcher on Linux (tools/launcher_window.py: the Windows launcher's window, with the settings, the language
# and Play), as "Festival of Blood Launcher" in the port's folder and the application menu's entry start it.
#   - the game not built yet: the installer (tools/install_gui.sh);
#   - no window possible here (no desktop, no setup Python with Tk): the game itself (tools/play.sh), as "Play Festival of Blood".
# Its arguments go to the launcher (--page <n>).
here="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)" || exit 1
cd "$here" || exit 1
[ -x "$here/work/port/build/FestivalOfBlood" ] || exec bash "$here/tools/install_gui.sh"
py="$here/tools-cache/python/bin/python3"
if [ -x "$py" ] && { [ -n "${DISPLAY:-}" ] || [ -n "${WAYLAND_DISPLAY:-}" ]; }; then
    "$py" -I "$here/tools/launcher_window.py" "$@"
    rc=$?
    [ $rc = 3 ] || exit $rc        # (3: no window could open)
fi
exec bash "$here/tools/play.sh"
