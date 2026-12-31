#!/bin/sh
# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

# Static analysis of the firmware sources with cppcheck (warnings, performance, portability).
# ESP-IDF itself is not given to it; the board macros are those of m1v1. The core is checked in its
# own repository, only its headers are read here. Findings checked and found to be false are listed
# with their reason in cppcheck-suppressions.txt.
#   tests/lint/cppcheck.sh
set -eu
cd "$(dirname "$0")/../.."
cppcheck --version
cppcheck -q -j4 --std=c++20 --enable=warning,performance,portability --error-exitcode=1 \
    --inline-suppr --suppressions-list=tests/lint/cppcheck-suppressions.txt \
    --template='{file}:{line}: {severity} {id}: {message}' \
    '-Dasm(x)=' -DLGAL_BOARD_ID='"m1v1"' -DLGAL_BOARD_MODEL='"LGAL Meter"' \
    -DLGAL_BOARD_HEADER='"meter/boards/m1v1.h"' \
    -Icomponents/lgal_core/include -Icomponents/meter_hal/include \
    -Icomponents/meter_app/include -Icomponents/webui/include \
    -Icomponents/meter_display/include -Icomponents/lgal_core/optional/lgal_display/include \
    -i components/lgal_core \
    components main
