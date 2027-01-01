#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Plays Quake on a PC from a script (port/autorun.h), with a made-up gamepad
# whose reports go through the port kit's own decoder:
#
#   tools/host/run.sh <folder with id1/pak0.pak> <script> [the engine's arguments]
#
# The folder must be one to write in: config.cfg, the saved games and the
# pictures (shots/) go there. It needs managed_components/: build for the
# badge once. And gcc -m32: the engine is made for 32 bits.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
data=$(cd "$1" && pwd)
script=$2
shift 2
out=$root/build/host
mkdir -p "$out"
engine=$root/components/quake/esp32-quake/components/quakegeneric/quakegeneric/source
port=$root/components/quake/port
kit=$root/port-kit/components
managed=$root/managed_components
include=(-I "$root/tools/host/stubs" -I "$port" -I "$managed/badgeteam__badge-bsp" -I "$managed/badgeteam__hid-host/include"
    -I "$managed/espressif__usb_host_hid/include" -I "$kit/tpk_badge_hid/include" -I "$kit/tpk_crashlog/include"
    -I "$root/port-kit/test/stubs" -iquote "$engine")
flags=(-m32 -O1 -g -D_GNU_SOURCE -fno-strict-aliasing -fcommon)
# The engine's list of files, as the badge's build has it
for name in $(sed -n '/^set(engine_srcs/,/^)/p' "$root/components/quake/CMakeLists.txt" | grep -o '[a-z_0-9]*\.c'); do
    object=$out/$name.o
    [ "$object" -nt "$engine/$name" ] || gcc "${flags[@]}" -std=gnu11 -include assert.h -w -Wno-implicit-function-declaration -Wno-int-conversion \
        -Wno-incompatible-pointer-types -I "$root/tools/host/stubs" -iquote "$engine" -c "$engine/$name" -o "$object"
done
gcc "${flags[@]}" -std=gnu11 -Wall -Wno-unused "${include[@]}" -Wl,--wrap=IN_Move -o "$out/quake" \
    "$root/tools/host/main.c" "$port"/{autorun,usb_pad,usb_pad_test,q_pad,q_input,q_sys,q_vid}.c \
    "$kit/tpk_badge_hid/src/badge_hid_drivers.c" "$managed"/badgeteam__hid-host/src/hid_{gamepad,layout}.c "$out"/*.c.o -lm
cp "$script" "$data/autorun.txt"
"$out/quake" "$data" "$@"
