#!/bin/sh
# Starts Daytona USA 2 from this folder (saves and settings in save/, the
# recompiler's cache in cache/). Steam: Add a Non-Steam Game > Browse > this
# file. Options go to cab603 (./cab603 --help), e.g. ./cab603.sh --size 1280x720
cd "$(dirname "$0")" || exit 1
mkdir -p save roms
exec ./cab603 "$@"
