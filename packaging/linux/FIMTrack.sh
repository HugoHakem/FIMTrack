#!/bin/sh
# Starts FIMTrack from wherever this folder was extracted
here=$(dirname "$(readlink -f "$0")")
exec "$here/bin/FIMTrack" "$@"
