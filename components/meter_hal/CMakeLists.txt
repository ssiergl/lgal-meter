# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

idf_component_register(
    INCLUDE_DIRS "include"
    REQUIRES lgal_core esp_driver_gpio esp_driver_spi
)
