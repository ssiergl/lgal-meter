# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

idf_component_register(
    SRCS "src/curve.cpp" "src/feed.cpp" "src/screens.cpp" "src/show.cpp"
    INCLUDE_DIRS "include"
    REQUIRES lgal_core lgal_display meter_app meter_hal
)

lgal_display_texts("${COMPONENT_DIR}/lang" "meter::display" "meter_texts")
