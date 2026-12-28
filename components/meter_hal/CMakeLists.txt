# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

idf_component_register(
    SRCS
        "src/ads1115.cpp"
        "src/ezo.cpp"
        "src/ezo_core.cpp"
        "src/pt1000.cpp"
    INCLUDE_DIRS "include"
    REQUIRES lgal_core esp_driver_gpio esp_driver_i2c esp_driver_spi esp_driver_uart
)
