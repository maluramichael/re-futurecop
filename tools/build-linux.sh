#!/bin/sh
# Linux build of engine and launcher (docs/linux.md): the same steps as on macOS, into .local/bin-linux.
#   sh tools/build-linux.sh [-t [<part of a test name> | --changed]]
# Needs: cmake, clang (or CC and CXX) and SDL2 with its headers; ffmpeg for the films.
exec sh "$(dirname "$0")/build-mac.sh" "$@"
