#!/bin/sh
# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

# Builds the fuzzer of the meter's parsers with AddressSanitizer and UndefinedBehaviorSanitizer
# and runs it (no ESP-IDF needed). Its engine and the fuzzer of the core's parsers are in
# components/lgal_core/tests/fuzz.
#   tests/fuzz/run.sh [rounds per target] [seed]   (HOST_CXX=clang++: other compiler)
set -e
cd "$(dirname "$0")/../.."
OUT="${TMPDIR:-/tmp}/lgal_meter_fuzz"
mkdir -p "$OUT"
${HOST_CXX:-c++} -std=c++20 -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all \
    -Wall -Wextra -Werror \
    -I components/lgal_core/include \
    -I components/lgal_core/tests/fuzz \
    -I components/meter_hal/include \
    -I components/meter_app/include \
    tests/fuzz/fuzz_parsers.cpp \
    components/meter_hal/src/ezo_core.cpp \
    components/meter_app/src/adjust_core.cpp \
    components/meter_app/src/cal_core.cpp \
    components/meter_app/src/cal_json.cpp \
    components/meter_app/src/config_core.cpp \
    components/meter_app/src/history_core.cpp \
    components/lgal_core/src/json.cpp \
    components/lgal_core/src/json_reader.cpp \
    -o "$OUT/fuzz_parsers"
ASAN_OPTIONS=detect_leaks=0 "$OUT/fuzz_parsers" "$@"
