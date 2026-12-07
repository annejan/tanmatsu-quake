#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Makes Quake's music small enough for the badge.
#
# The game plays a track from memory (components/quake/port/cd_ogg.c), and
# Quake's own heap takes 20 MB of the 32 MB of PSRAM. The 2021 re-release's
# tracks are up to 15 MB. This makes them 22050 Hz Ogg Vorbis of about
# 64 kbit/s: 1 to 4 MB each, and on the badge's speaker no different.
#
# Usage: tools/music.sh FROM TO
#   FROM  a folder with track02.ogg to track11.ogg (the re-release's
#         rerelease/id1/music), or with track02.wav and the rest
#   TO    the folder to write them to: id1/music of the game's folder on the
#         SD card, /quake/id1/music
#
# Needs ffmpeg with libvorbis.

set -euo pipefail

if [ $# -ne 2 ]; then
    echo "Usage: $0 FROM TO" >&2
    exit 2
fi
from=$1
to=$2
mkdir -p "$to"

shopt -s nullglob nocaseglob
found=0
for src in "$from"/track[0-9][0-9].ogg "$from"/track[0-9][0-9].wav "$from"/track[0-9][0-9].flac; do
    name=$(basename "$src")
    out="$to/$(echo "${name%.*}" | tr 'A-Z' 'a-z').ogg"
    echo "$name -> $out"
    ffmpeg -hide_banner -loglevel error -y -i "$src" -vn -ar 22050 -ac 2 -c:a libvorbis -q:a 1 "$out"
    found=$((found + 1))
done

if [ "$found" -eq 0 ]; then
    echo "No trackNN.ogg, .wav or .flac in $from" >&2
    exit 1
fi
du -ch "$to"/track*.ogg | tail -1
