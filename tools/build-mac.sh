#!/bin/sh
# Builds the engine natively on macOS (Apple Silicon) with clang and SDL2 into .local/bin-mac (docs/macos.md).
#   sh tools/build-mac.sh [-t [<part of a test name>]]      -t also runs the tests, unseen and without sound
#   sh tools/build-mac.sh -t --changed      only what the changes against origin/master can break (tools/testmap.py)
# Game data: FUTURECOP_GAME_DIR, else .local/game of this or the main work tree, else ~/Games/futurecop.
# FUTURECOP_JOBS: compilers and test programs at once, default 4. ANVIL_DIR: a local checkout of anvil.
# Needs: brew install cmake sdl2; ffmpeg for the films.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
build="$root/.local/build-mac"
bin="$root/.local/bin-mac"
jobs=${FUTURECOP_JOBS:-4}
mkdir -p "$root/.local"
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_RUNTIME_OUTPUT_DIRECTORY="$bin" \
  ${ANVIL_DIR:+"-DFETCHCONTENT_SOURCE_DIR_ANVIL=$ANVIL_DIR"} > "$root/.local/configure-mac.log" 2>&1 ||
  { cat "$root/.local/configure-mac.log" >&2; exit 1; }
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
if [ "${2:-}" = "--changed" ]; then
  names=$(uv run --no-project python -I "$root/tools/testmap.py")
  # The map reads the sources, some of their cases are only in the Windows program.
  "$bin/futurecop_test" --list > "$root/.local/cases-mac.txt"
  names=$(printf '%s\n' "$names" | grep -xFf "$root/.local/cases-mac.txt" || true)
  failed=0
  # ponytail: one case after the other, tools/test.py (parallel) is Windows only
  for name in $names; do
    nice "$bin/futurecop_test" "${game:-$root/.local/no-game}" "=$name" || failed=1
  done
  exit $failed
fi
nice "$bin/futurecop_test" "${game:-$root/.local/no-game}" ${2:+"$2"}
