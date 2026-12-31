# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

idf_component_register(
    SRCS
        "src/adjust_core.cpp"
        "src/adjust.cpp"
        "src/alarms.cpp"
        "src/cal_core.cpp"
        "src/cal.cpp"
        "src/cal_json.cpp"
        "src/condition_core.cpp"
        "src/condition.cpp"
        "src/config_core.cpp"
        "src/config.cpp"
        "src/history_core.cpp"
        "src/history.cpp"
        "src/history_api.cpp"
        "src/limits_core.cpp"
        "src/limits.cpp"
        "src/probe_core.cpp"
        "src/probe.cpp"
        "src/temperature_core.cpp"
        "src/temperature.cpp"
        "src/readings.cpp"
        "src/state_json.cpp"
        "src/meter_api.cpp"
        "src/ha_core.cpp"
        "src/ha.cpp"
        "src/variant.cpp"
    INCLUDE_DIRS "include"
    REQUIRES meter_hal lgal_core esp_http_server nvs_flash
    PRIV_REQUIRES esp_timer littlefs
)
