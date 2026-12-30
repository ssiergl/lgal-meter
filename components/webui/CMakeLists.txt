# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

idf_component_register(
    SRCS "src/webui.cpp"
    INCLUDE_DIRS "include"
    REQUIRES lgal_core
    # the meter's texts on the pages of lgal_core (lgal::sysapi::add_i18n)
    EMBED_TXTFILES "core_i18n.js"
)
