#!/bin/bash
# Starts AlabasterScreen, first compiling it when the source has changed.
#
# Moonraker updates a git_repo by pulling the source and restarting the
# service, and has no step for compiling, so that happens here. A build that
# fails leaves the previous version running.
#
#   scripts/launch.sh [alabaster-screen options]
#   scripts/launch.sh --build-only
set -u

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build="$root/build"
installed="$build/installed"
program="$installed/alabaster-screen"

say() {
    echo "$1"
    # The service's own terminal is the printer's screen.
    if [ -t 0 ]; then printf '\n  %s\n' "$1" >/dev/tty 2>/dev/null || true; fi
}

parallel_jobs() {
    local cores memory
    cores=$(($(nproc) - 1))
    memory=$(($(awk '/^MemAvailable/ {print $2}' /proc/meminfo) / 400000))
    [ "$memory" -lt "$cores" ] && cores=$memory
    [ "$cores" -lt 1 ] && cores=1
    echo "$cores"
}

compile() {
    # At the lowest priority, so Klipper keeps its timing.
    nice -n 19 cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release \
        -DALABASTER_SCREEN_TESTS=OFF -DALABASTER_SCREEN_SIMULATOR=OFF &&
        nice -n 19 cmake --build "$build" --target alabaster-screen --parallel "$(parallel_jobs)" &&
        mkdir -p "$installed" &&
        cp "$build/alabaster-screen" "$program.new" &&
        mv "$program.new" "$program" &&
        echo "$revision" >"$installed/revision"
}

revision="$(git -C "$root" rev-parse HEAD)"
if [ ! -x "$program" ] || [ "$(cat "$installed/revision" 2>/dev/null)" != "$revision" ]; then
    if [ -t 0 ]; then chvt "$(tty | tr -dc '0-9')" 2>/dev/null || true; fi
    say "Building AlabasterScreen. This takes a few minutes."
    if ! compile; then
        if [ "${1:-}" = "--build-only" ] || [ ! -x "$program" ]; then
            say "AlabasterScreen could not be built."
            exit 1
        fi
        say "AlabasterScreen could not be built. Starting the previous version."
    fi
fi

[ "${1:-}" = "--build-only" ] && exit 0
exec "$program" "$@"
