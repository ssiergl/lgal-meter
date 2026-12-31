#!/bin/bash
# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds the display for this computer: tools/mock/display/build.sh [output folder]
# LVGL has to be there: after the first build of the firmware (idf.py build) it is in managed_components/.
set -euo pipefail
cd "$(dirname "$0")/../../.."
out=${1:-build-display}
core=components/lgal_core display=components/lgal_core/optional/lgal_display lvgl=managed_components/lvgl__lvgl
[ -f "$lvgl/lvgl.h" ] || { echo "LVGL is not there yet: build the firmware once (idf.py build)" >&2; exit 3; }
mkdir -p "$out/objects"
"$display/host/lvgl.sh" "$lvgl" "$out"
python3 "$display/tools/texts.py" "$display/lang" lgal::display "$out/display_texts.h" "$out/display_texts.cpp"
python3 "$display/tools/texts.py" components/meter_display/lang meter::display "$out/meter_texts.h" "$out/meter_texts.cpp"
python3 "$display/tools/logo.py" "${LGAL_BRAND_DIR:-brand}/export/lgal-plaque-256.png" 160 08131c "$out/logo.c"
flags=(-O1 -Wall -Wextra -DLV_CONF_INCLUDE_SIMPLE -I "$out" -I "$display/include" -I "$display/conf" -I "$display/host"
    -I components/meter_display/include -I "$core/include" -isystem "$lvgl")
sources=("$display"/src/{keys,language,light,look,pictures}.cpp "$display/host/computer.cpp" "$out"/{display,meter}_texts.cpp
    components/meter_display/src/{curve,screens}.cpp "$core"/src/{json,json_reader}.cpp tools/mock/display/preview.cpp)
pids=()
for f in "${sources[@]}"; do
    ${CXX:-c++} -std=c++20 "${flags[@]}" -c "$f" -o "$out/objects/$(basename "$f").o" & pids+=($!)
done
for f in "$display"/src/fonts/*.c "$out/logo.c"; do
    ${CC:-cc} "${flags[@]}" -c "$f" -o "$out/objects/$(basename "$f").o" & pids+=($!)
done
for p in "${pids[@]}"; do wait "$p"; done
${CXX:-c++} "$out"/objects/*.o "$out/liblvgl.a" -o "$out/preview"
