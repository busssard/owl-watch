#!/bin/sh
# Runs a program on a screen that nobody sees, with an empty home and a bus of its own that starts nothing: headless.sh PROGRAM ...
R=$(mktemp -d /tmp/owlapp.XXXXXX); mkdir $R/run $R/home; chmod 700 $R/run; D=$(dirname "$(readlink -f "$0")")
export XDG_RUNTIME_DIR=$R/run OWL_HOME=$HOME HOME=$R/home XDG_CONFIG_HOME=$R/home/c XDG_DATA_HOME=$R/home/d XDG_CACHE_HOME=$R/home/k GSETTINGS_BACKEND=memory; unset DISPLAY WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS
dbus-run-session --config-file=$D/bus.conf -- sh -c '
gnome-shell --headless --wayland --no-x11 --virtual-monitor 1280x860 --wayland-display owl-app > "$XDG_RUNTIME_DIR/shell.log" 2>&1 & G=$!
i=0; while [ ! -S "$XDG_RUNTIME_DIR/owl-app" ] && [ $i -lt 100 ]; do sleep .1; i=$((i+1)); done; sleep 1
WAYLAND_DISPLAY=owl-app GDK_BACKEND=wayland GSK_RENDERER=cairo "$@"; R=$?; kill $G; sleep .5; kill -9 $G 2>/dev/null; exit $R' sh "$@"
R2=$?; [ -n "$SHELL_LOG" ] && cp $R/run/shell.log "$SHELL_LOG"; rm -rf $R; exit $R2
