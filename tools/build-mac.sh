#!/bin/sh
# Builds the engine and the launcher natively on macOS (Apple Silicon) with clang and SDL2 into .local/bin-mac
# (docs/macos.md). On Linux tools/build-linux.sh runs the same script and builds into .local/bin-linux (docs/linux.md).
#   sh tools/build-mac.sh [-t [<part of a test name>]]      -t also runs the tests, unseen and without sound
#   sh tools/build-mac.sh -t --changed      only what the changes against origin/master can break (tools/testmap.py)
# Game data: FUTURECOP_GAME_DIR, else .local/game of this or the main work tree, else ~/Games/futurecop.
# FUTURECOP_JOBS: compilers and test programs at once, default 4. ANVIL_DIR: a local checkout of anvil.
# Needs: brew install cmake sdl2; ffmpeg for the films.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
os=mac
if [ "$(uname -s)" = Linux ]; then
  os=linux
  export CC="${CC:-clang}" CXX="${CXX:-clang++}"  # the compiler of the CI
fi
build="$root/.local/build-$os"
bin="$root/.local/bin-$os"
jobs=${FUTURECOP_JOBS:-4}
mkdir -p "$root/.local"
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_RUNTIME_OUTPUT_DIRECTORY="$bin" \
  ${ANVIL_DIR:+"-DFETCHCONTENT_SOURCE_DIR_ANVIL=$ANVIL_DIR"} > "$root/.local/configure-$os.log" 2>&1 ||
  { cat "$root/.local/configure-$os.log" >&2; exit 1; }
nice cmake --build "$build" --parallel "$jobs"
[ "${1:-}" = "-t" ] || exit 0

game=${FUTURECOP_GAME_DIR:-}
if [ -z "$game" ]; then
  main=$(dirname "$(git -C "$root" rev-parse --path-format=absolute --git-common-dir)")
  for dir in "$root/.local/game" "$main/.local/game" "$HOME/Games/futurecop"; do
    if [ -d "$dir" ]; then game=$dir; break; fi
  done
fi
export FUTURECOP_BACKGROUND=1 SDL_AUDIODRIVER=dummy
# Without a window of the desktop the tests run over SSH too.
[ $os = mac ] || export SDL_VIDEODRIVER=offscreen
if [ "${2:-}" = "--changed" ]; then
  names=$(uv run --no-project python -I "$root/tools/testmap.py")
  # The map reads the sources, some of their cases are only in the Windows program.
  "$bin/futurecop_test" --list > "$root/.local/cases-$os.txt"
  names=$(printf '%s\n' "$names" | grep -xFf "$root/.local/cases-$os.txt" || true)
  failed=0
  # ponytail: one case after the other, tools/test.py (parallel) is Windows only
  for name in $names; do
    nice "$bin/futurecop_test" "${game:-$root/.local/no-game}" "=$name" || failed=1
  done
  exit $failed
fi
nice "$bin/futurecop_test" "${game:-$root/.local/no-game}" ${2:+"$2"}
