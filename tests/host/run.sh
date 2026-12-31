#!/bin/sh
# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

# Builds and runs the host tests of the meter (no ESP-IDF needed): each suite with the sources it
# tests. Those of the core are in components/lgal_core/tests/host.
#   tests/host/run.sh        tests
#   SAN=1 tests/host/run.sh  under AddressSanitizer and UndefinedBehaviorSanitizer
#   HOST_CXX=clang++ …       other compiler (default c++)
set -e
cd "$(dirname "$0")/../.."
OUT="${TMPDIR:-/tmp}/lgal_meter_host_tests"
mkdir -p "$OUT"
CXX="${HOST_CXX:-c++} -std=c++20 -O1 -Wall -Wextra -Werror"
if [ -n "$SAN" ]; then
    CXX="$CXX -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all"
    export ASAN_OPTIONS=detect_leaks=0  # LeakSanitizer is not available on macOS
fi

# suite NAME SOURCE…: builds tests/host/test_NAME.cpp with the named files of components/ and runs it.
# What a source needs of ESP-IDF comes from stubs/, the test simulates the chips.
suite() {
    name=$1
    shift
    srcs=""
    for s in "$@"; do srcs="$srcs components/$s"; done
    echo
    # shellcheck disable=SC2086  # $CXX and $srcs are word lists
    $CXX '-DLGAL_BOARD_HEADER="meter/boards/m1v1.h"' -I tests/host/stubs \
        -I components/lgal_core/include -I components/lgal_core/optional/lgal_display/include \
        -I components/meter_hal/include -I components/meter_app/include -I components/meter_display/include \
        "tests/host/test_$name.cpp" $srcs -o "$OUT/$name"
    "$OUT/$name"
}

suite pt1000 meter_hal/src/pt1000.cpp
suite temperature meter_app/src/temperature_core.cpp meter_app/src/state_json.cpp meter_app/src/limits_core.cpp \
    meter_app/src/probe_core.cpp \
    meter_app/src/condition_core.cpp meter_app/src/cal_core.cpp meter_app/src/cal_json.cpp meter_app/src/config_core.cpp \
    meter_hal/src/ezo_core.cpp lgal_core/src/posix_tz.cpp lgal_core/src/json.cpp lgal_core/src/json_reader.cpp
suite adjust meter_app/src/adjust.cpp meter_app/src/adjust_core.cpp lgal_core/src/json.cpp lgal_core/src/json_reader.cpp
suite ads1115 meter_hal/src/ads1115.cpp meter_hal/src/pt1000.cpp meter_app/src/temperature.cpp \
    meter_app/src/temperature_core.cpp meter_app/src/adjust_core.cpp lgal_core/src/json.cpp lgal_core/src/json_reader.cpp
suite ezo meter_hal/src/ezo.cpp meter_hal/src/ezo_core.cpp
suite cal meter_app/src/cal_core.cpp meter_app/src/cal_json.cpp meter_app/src/config_core.cpp meter_hal/src/ezo_core.cpp \
    lgal_core/src/json.cpp lgal_core/src/json_reader.cpp
suite probe meter_app/src/probe.cpp meter_app/src/probe_core.cpp meter_app/src/cal.cpp meter_app/src/cal_core.cpp \
    meter_app/src/cal_json.cpp meter_app/src/condition.cpp meter_app/src/condition_core.cpp meter_app/src/state_json.cpp \
    meter_app/src/config_core.cpp meter_app/src/readings.cpp meter_app/src/limits_core.cpp meter_app/src/alarms.cpp \
    meter_app/src/temperature_core.cpp meter_hal/src/ezo.cpp \
    meter_hal/src/ezo_core.cpp lgal_core/src/posix_tz.cpp lgal_core/src/json.cpp lgal_core/src/json_reader.cpp
suite condition meter_app/src/condition.cpp meter_app/src/condition_core.cpp meter_app/src/state_json.cpp \
    meter_app/src/limits_core.cpp \
    meter_app/src/cal_core.cpp meter_app/src/cal_json.cpp meter_app/src/config_core.cpp meter_app/src/probe_core.cpp \
    meter_app/src/temperature_core.cpp meter_hal/src/ezo_core.cpp lgal_core/src/posix_tz.cpp lgal_core/src/json.cpp \
    lgal_core/src/json_reader.cpp
suite ha meter_app/src/ha_core.cpp meter_app/src/state_json.cpp meter_app/src/limits_core.cpp \
    meter_app/src/config_core.cpp meter_app/src/probe_core.cpp \
    meter_app/src/temperature_core.cpp meter_app/src/condition_core.cpp meter_app/src/cal_core.cpp meter_app/src/cal_json.cpp \
    meter_hal/src/ezo_core.cpp lgal_core/src/ha_core.cpp lgal_core/src/ws_core.cpp lgal_core/src/posix_tz.cpp \
    lgal_core/src/json.cpp lgal_core/src/json_reader.cpp
suite limits meter_app/src/limits_core.cpp
suite alarms meter_app/src/alarms.cpp meter_app/src/limits_core.cpp meter_app/src/probe_core.cpp meter_app/src/temperature_core.cpp
suite history meter_app/src/history_core.cpp meter_hal/src/ezo_core.cpp lgal_core/src/json.cpp
suite display meter_display/src/feed.cpp meter_app/src/cal_core.cpp meter_app/src/condition_core.cpp \
    meter_app/src/config_core.cpp meter_hal/src/ezo_core.cpp lgal_core/src/posix_tz.cpp lgal_core/src/json.cpp \
    lgal_core/src/json_reader.cpp
suite config meter_app/src/config.cpp meter_app/src/config_core.cpp lgal_core/src/json.cpp lgal_core/src/json_reader.cpp
