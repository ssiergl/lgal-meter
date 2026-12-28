# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

idf_component_register(
    SRCS
        "src/config_core.cpp"
        "src/config.cpp"
        "src/probe_core.cpp"
        "src/probe.cpp"
        "src/temperature_core.cpp"
        "src/temperature.cpp"
        "src/state_json.cpp"
        "src/meter_api.cpp"
    INCLUDE_DIRS "include"
    REQUIRES meter_hal lgal_core esp_http_server nvs_flash
)
